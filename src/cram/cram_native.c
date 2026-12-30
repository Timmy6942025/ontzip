/*
 * Native CRAM v3.1 reader/writer prototype.
 *
 * Container, slice, compression-header, data-series and feature logic are
 * implemented from the CRAM v3.1 specification.  Block compression uses
 * cram_codecs.c (gzip via zlib, rANS Nx16 implemented in this prototype).
 */
#include "cram_native.h"
#include "cram_common.h"
#include "cram_codecs.h"
#include "cram_gzip.h"

#include <math.h>
#include <errno.h>
#include <time.h>
#include <sys/time.h>
#include <sys/stat.h>

/* ------------------------------------------------------------------ */
/* Stats                                                              */
/* ------------------------------------------------------------------ */

static int64_t g_last_records, g_last_bases, g_last_bytes, g_last_containers, g_last_blocks, g_last_ms;
static int64_t g_last_out_bytes;
int64_t cram_last_records(void) { return g_last_records; }
int64_t cram_last_bases(void) { return g_last_bases; }
int64_t cram_last_bytes(void) { return g_last_bytes; }
int64_t cram_last_containers(void) { return g_last_containers; }
int64_t cram_last_blocks(void) { return g_last_blocks; }
int64_t cram_last_ms(void) { return g_last_ms; }
int64_t cram_last_out_bytes(void) { return g_last_out_bytes; }

static int64_t now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

static uint32_t crc32_buf(const uint8_t *data, size_t len) {
    return cram_crc32(0, data, len);
}

/* ------------------------------------------------------------------ */
/* Reference database                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
    char *name;
    int64_t len;
    int64_t offset;
    int line_bases;
    int line_width;
    uint8_t m5[16];
    int has_m5;
    char *ur;
    uint8_t *seq;
    size_t seq_len;
} RefContig;

typedef struct {
    char *fasta_path;
    RefContig *contigs;
    int n;
} RefDB;

static void refdb_free(RefDB *db) {
    if (!db) return;
    for (int i = 0; i < db->n; i++) {
        free(db->contigs[i].name);
        free(db->contigs[i].ur);
        free(db->contigs[i].seq);
    }
    free(db->contigs);
    free(db->fasta_path);
    memset(db, 0, sizeof(*db));
}

static int refdb_add(RefDB *db, const char *name, int64_t len, int64_t offset, int lb, int lw) {
    RefContig *nc = (RefContig *)realloc(db->contigs, (size_t)(db->n + 1) * sizeof(RefContig));
    if (!nc) return -1;
    db->contigs = nc;
    RefContig *c = &db->contigs[db->n++];
    memset(c, 0, sizeof(*c));
    c->name = strdup(name);
    c->len = len;
    c->offset = offset;
    c->line_bases = lb;
    c->line_width = lw;
    return c->name ? 0 : -1;
}

static int refdb_load_fai(RefDB *db, const char *fai_path) {
    FILE *f = fopen(fai_path, "r");
    if (!f) return -1;
    char line[4096];
    while (fgets(line, sizeof(line), f)) {
        char name[1024];
        long long len, off;
        int lb, lw;
        if (sscanf(line, "%1023s %lld %lld %d %d", name, &len, &off, &lb, &lw) == 5) {
            if (refdb_add(db, name, len, off, lb, lw) < 0) { fclose(f); return -1; }
        }
    }
    fclose(f);
    return 0;
}

static int refdb_scan_fasta(RefDB *db, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    char line[65536];
    char cur[1024] = {0};
    int64_t len = 0, offset = 0;
    int lb = 0, lw = 0;
    int in_seq = 0;
    int64_t pos = 0;
    while (fgets(line, sizeof(line), f)) {
        size_t ll = strlen(line);
        if (line[0] == '>') {
            if (cur[0]) {
                if (refdb_add(db, cur, len, offset, lb, lw) < 0) { fclose(f); return -1; }
            }
            cur[0] = 0;
            sscanf(line + 1, "%1023s", cur);
            len = 0; offset = pos + (int64_t)ll; lb = 0; lw = 0; in_seq = 0;
        } else if (cur[0]) {
            int bases = 0;
            for (size_t i = 0; i < ll; i++) {
                if (line[i] != '\n' && line[i] != '\r') bases++;
            }
            if (!in_seq && bases > 0) { lb = bases; lw = (int)ll; in_seq = 1; }
            len += bases;
        }
        pos += (int64_t)ll;
    }
    if (cur[0]) {
        if (refdb_add(db, cur, len, offset, lb, lw) < 0) { fclose(f); return -1; }
    }
    fclose(f);
    return 0;
}

static int refdb_open(RefDB *db, const char *fasta_path) {
    memset(db, 0, sizeof(*db));
    db->fasta_path = strdup(fasta_path);
    if (!db->fasta_path) return -1;
    char fai[4096];
    snprintf(fai, sizeof(fai), "%s.fai", fasta_path);
    if (refdb_load_fai(db, fai) == 0 && db->n > 0) return 0;
    refdb_free(db);
    memset(db, 0, sizeof(*db));
    db->fasta_path = strdup(fasta_path);
    if (!db->fasta_path) return -1;
    return refdb_scan_fasta(db, fasta_path);
}

static int refdb_find(RefDB *db, const char *name) {
    for (int i = 0; i < db->n; i++) {
        if (strcmp(db->contigs[i].name, name) == 0) return i;
    }
    return -1;
}

static int refdb_load(RefDB *db, int idx) {
    if (idx < 0 || idx >= db->n) return -1;
    RefContig *c = &db->contigs[idx];
    if (c->seq) return 0;
    FILE *f = fopen(db->fasta_path, "rb");
    if (!f) return -1;
    if (fseeko(f, (off_t)c->offset, SEEK_SET) != 0) { fclose(f); return -1; }
    uint8_t *seq = (uint8_t *)malloc((size_t)c->len + 1);
    if (!seq) { fclose(f); return -1; }
    size_t got = 0;
    uint8_t buf[1 << 20];
    while (got < (size_t)c->len) {
        size_t n = fread(buf, 1, sizeof(buf), f);
        if (n == 0) break;
        for (size_t i = 0; i < n && got < (size_t)c->len; i++) {
            uint8_t ch = buf[i];
            if (ch == '\n' || ch == '\r' || ch == ' ' || ch == '\t') continue;
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            seq[got++] = ch;
        }
    }
    fclose(f);
    if (got != (size_t)c->len) { free(seq); return -1; }
    seq[got] = 0;
    c->seq = seq;
    c->seq_len = got;
    return 0;
}

/* ------------------------------------------------------------------ */
/* BAM input                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
    char *name;
    int64_t len;
    uint8_t m5[16];
    int has_m5;
    char *ur;
} BamRef;


/* ------------------------------------------------------------------ */
/* Self-contained BAM reader (raw BAM or BGZF/gzip via cram_gzip)     */
/* ------------------------------------------------------------------ */

typedef struct {
    FILE *f;
    int mode; /* 0 raw, 1 bgzf/gzip streaming, 2 whole-file gzip fallback */
    uint8_t *buf;
    size_t buf_len, buf_pos, buf_cap;
    uint8_t *all;
    size_t all_len, all_pos;
    int eof;
} BamGz;

static int bam_fread_exact(FILE *f, void *buf, size_t len) {
    uint8_t *p = (uint8_t *)buf;
    size_t got = 0;
    while (got < len) {
        size_t n = fread(p + got, 1, len - got, f);
        if (n == 0) return -1;
        got += n;
    }
    return 0;
}

static int bam_gz_read_member_header(FILE *f, uint8_t *hdr, size_t *hlen, size_t *total_size) {
    if (bam_fread_exact(f, hdr, 10) < 0) return -1;
    if (hdr[0] != 0x1f || hdr[1] != 0x8b || hdr[2] != 8) return -1;
    uint8_t flg = hdr[3];
    if (flg & 0xE0u) return -1;
    size_t p = 10;
    *total_size = 0;
    if (flg & 0x04u) {
        uint8_t xl[2];
        if (bam_fread_exact(f, xl, 2) < 0) return -1;
        if (p + 2 > 65536) return -1;
        hdr[p++] = xl[0]; hdr[p++] = xl[1];
        uint32_t xlen = (uint32_t)xl[0] | ((uint32_t)xl[1] << 8);
        if (p + xlen > 65536) return -1;
        if (xlen && bam_fread_exact(f, hdr + p, xlen) < 0) return -1;
        size_t q = p, qend = p + xlen;
        while (q + 4 <= qend) {
            uint8_t si1 = hdr[q], si2 = hdr[q + 1];
            uint32_t slen = (uint32_t)hdr[q + 2] | ((uint32_t)hdr[q + 3] << 8);
            q += 4;
            if (q + slen > qend) break;
            if (si1 == 'B' && si2 == 'C' && slen == 2) {
                *total_size = ((size_t)hdr[q] | ((size_t)hdr[q + 1] << 8)) + 1;
            }
            q += slen;
        }
        p += xlen;
    }
    if (flg & 0x08u) {
        for (;;) {
            uint8_t c;
            if (bam_fread_exact(f, &c, 1) < 0) return -1;
            if (p >= 65536) return -1;
            hdr[p++] = c;
            if (c == 0) break;
        }
    }
    if (flg & 0x10u) {
        for (;;) {
            uint8_t c;
            if (bam_fread_exact(f, &c, 1) < 0) return -1;
            if (p >= 65536) return -1;
            hdr[p++] = c;
            if (c == 0) break;
        }
    }
    if (flg & 0x02u) {
        uint8_t c[2];
        if (bam_fread_exact(f, c, 2) < 0) return -1;
        if (p + 2 > 65536) return -1;
        hdr[p++] = c[0]; hdr[p++] = c[1];
    }
    *hlen = p;
    return 0;
}

static int bam_gz_refill(BamGz *g) {
    g->buf_pos = 0;
    g->buf_len = 0;
    if (g->mode == 0) {
        if (g->eof) return 0;
        if (!g->buf) { g->buf_cap = 65536; g->buf = (uint8_t *)malloc(g->buf_cap); if (!g->buf) return -1; }
        size_t n = fread(g->buf, 1, g->buf_cap, g->f);
        if (n == 0) { g->eof = 1; return 0; }
        g->buf_len = n;
        return 1;
    }
    if (g->mode == 2) {
        if (g->all_pos >= g->all_len) { g->eof = 1; return 0; }
        if (!g->buf) { g->buf_cap = 65536; g->buf = (uint8_t *)malloc(g->buf_cap); if (!g->buf) return -1; }
        size_t n = g->all_len - g->all_pos;
        if (n > g->buf_cap) n = g->buf_cap;
        memcpy(g->buf, g->all + g->all_pos, n);
        g->all_pos += n;
        g->buf_len = n;
        return 1;
    }
    for (;;) {
        int c = fgetc(g->f);
        if (c == EOF) { g->eof = 1; return 0; }
        ungetc(c, g->f);
        uint8_t hdr[65536];
        size_t hlen = 0, total = 0;
        if (bam_gz_read_member_header(g->f, hdr, &hlen, &total) < 0) return -1;
        if (total == 0) {
            long cur = ftell(g->f);
            if (cur < 0) return -1;
            if (fseek(g->f, 0, SEEK_END) != 0) return -1;
            long end = ftell(g->f);
            if (end < cur) return -1;
            size_t rest = (size_t)(end - cur);
            if (fseek(g->f, cur, SEEK_SET) != 0) return -1;
            uint8_t *all = (uint8_t *)malloc(hlen + rest);
            if (!all) return -1;
            memcpy(all, hdr, hlen);
            if (rest && fread(all + hlen, 1, rest, g->f) != rest) { free(all); return -1; }
            size_t all_len = hlen + rest;
            int64_t need = cram_gzip_decompress(all, all_len, NULL, 0);
            if (need < 0) need = -need;
            if (need < 0) { free(all); return -1; }
            uint8_t *out = (uint8_t *)malloc((size_t)need + 1);
            if (!out) { free(all); return -1; }
            int64_t r = cram_gzip_decompress(all, all_len, out, (size_t)need);
            free(all);
            if (r < 0 || (size_t)r != (size_t)need) { free(out); return -1; }
            g->all = out;
            g->all_len = (size_t)need;
            g->all_pos = 0;
            g->mode = 2;
            if (g->all_len == 0) { g->eof = 1; return 0; }
            continue;
        }
        if (total < hlen || total > 65536) return -1;
        uint8_t *member = (uint8_t *)malloc(total);
        if (!member) return -1;
        memcpy(member, hdr, hlen);
        if (total > hlen && bam_fread_exact(g->f, member + hlen, total - hlen) < 0) { free(member); return -1; }
        if (!g->buf) { g->buf_cap = 65536; g->buf = (uint8_t *)malloc(g->buf_cap); if (!g->buf) { free(member); return -1; } }
        int64_t r = cram_gzip_decompress(member, total, g->buf, g->buf_cap);
        if (r < 0) {
            size_t need = (size_t)(-r);
            if (need > 16u * 1024u * 1024u) { free(member); return -1; }
            uint8_t *nb = (uint8_t *)realloc(g->buf, need + 1);
            if (!nb) { free(member); return -1; }
            g->buf = nb;
            g->buf_cap = need + 1;
            r = cram_gzip_decompress(member, total, g->buf, g->buf_cap);
        }
        free(member);
        if (r < 0) return -1;
        if (r == 0) continue;
        g->buf_len = (size_t)r;
        g->buf_pos = 0;
        return 1;
    }
}

static int bam_gz_open(BamGz *g, const char *path) {
    memset(g, 0, sizeof(*g));
    g->f = fopen(path, "rb");
    if (!g->f) return -1;
    int c0 = fgetc(g->f), c1 = fgetc(g->f);
    if (c0 == EOF || c1 == EOF) { fclose(g->f); g->f = NULL; return -1; }
    if (c0 == 0x1f && c1 == 0x8b) g->mode = 1;
    else g->mode = 0;
    rewind(g->f);
    return 0;
}

static int bam_gz_read(BamGz *g, void *dst, size_t len) {
    uint8_t *p = (uint8_t *)dst;
    size_t got = 0;
    while (got < len) {
        if (g->buf_pos >= g->buf_len) {
            int r = bam_gz_refill(g);
            if (r < 0) return -1;
            if (r == 0) break;
        }
        size_t avail = g->buf_len - g->buf_pos;
        size_t take = len - got;
        if (take > avail) take = avail;
        memcpy(p + got, g->buf + g->buf_pos, take);
        g->buf_pos += take;
        got += take;
    }
    return (int)got;
}

static int bam_gz_read_exact(BamGz *g, void *buf, size_t len) {
    uint8_t *p = (uint8_t *)buf;
    size_t got = 0;
    while (got < len) {
        int n = bam_gz_read(g, p + got, len - got);
        if (n <= 0) return -1;
        got += (size_t)n;
    }
    return 0;
}

static void bam_gz_close(BamGz *g) {
    if (g->f) fclose(g->f);
    free(g->buf);
    free(g->all);
    memset(g, 0, sizeof(*g));
}

typedef struct {
    char *text;
    size_t text_len;
    BamRef *refs;
    int n_ref;
    BamGz gz;
} BamReader;

typedef struct {
    int32_t refID, pos, mapq, flag, l_seq, next_refID, next_pos, tlen;
    char *qname;
    int qname_len;
    uint32_t *cigar;
    int n_cigar;
    uint8_t *seq;
    uint8_t *qual;
    uint8_t *aux;
    int aux_len;
} BamRec;

static void bamrec_free(BamRec *r) {
    free(r->qname); free(r->cigar); free(r->seq); free(r->qual); free(r->aux);
    memset(r, 0, sizeof(*r));
}

static int parse_hex_md5(const char *s, uint8_t out[16]) {
    if (strlen(s) < 32) return -1;
    for (int i = 0; i < 16; i++) {
        int hi = -1, lo = -1;
        char a = s[2*i], b = s[2*i+1];
        if (a >= '0' && a <= '9') hi = a - '0'; else if (a >= 'a' && a <= 'f') hi = a - 'a' + 10; else if (a >= 'A' && a <= 'F') hi = a - 'A' + 10;
        if (b >= '0' && b <= '9') lo = b - '0'; else if (b >= 'a' && b <= 'f') lo = b - 'a' + 10; else if (b >= 'A' && b <= 'F') lo = b - 'A' + 10;
        if (hi < 0 || lo < 0) return -1;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return 0;
}

static void parse_sq_line(const char *line, BamRef *ref) {
    const char *p = line;
    while (*p && *p != '\n') {
        if (p[0] == '\t' && p[1] && p[2] == ':') {
            char tag0 = p[1], tag1 = p[2];
            const char *v = p + 3;
            const char *e = v;
            while (*e && *e != '\t' && *e != '\n' && *e != '\r') e++;
            if (tag0 == 'M' && tag1 == '5') {
                char tmp[64];
                size_t n = (size_t)(e - v);
                if (n < sizeof(tmp)) {
                    memcpy(tmp, v, n); tmp[n] = 0;
                    if (parse_hex_md5(tmp, ref->m5) == 0) ref->has_m5 = 1;
                }
            } else if (tag0 == 'U' && tag1 == 'R') {
                free(ref->ur);
                ref->ur = (char *)malloc((size_t)(e - v) + 1);
                if (ref->ur) { memcpy(ref->ur, v, (size_t)(e - v)); ref->ur[e - v] = 0; }
            }
            p = e;
        } else {
            p++;
        }
    }
}

static int bam_open(BamReader *br, const char *path) {
    memset(br, 0, sizeof(*br));
    if (bam_gz_open(&br->gz, path) < 0) return -1;
    uint8_t magic[4];
    if (bam_gz_read_exact(&br->gz, magic, 4) < 0 || memcmp(magic, "BAM\1", 4) != 0) return -1;
    uint8_t b4[4];
    if (bam_gz_read_exact(&br->gz, b4, 4) < 0) return -1;
    int32_t l_text = (int32_t)rd_u32le(b4);
    if (l_text < 0) return -1;
    br->text = (char *)malloc((size_t)l_text + 1);
    if (!br->text) return -1;
    if (l_text && bam_gz_read_exact(&br->gz, br->text, (size_t)l_text) < 0) return -1;
    if (l_text && memchr(br->text, 0, (size_t)l_text) != NULL) return -1;
    br->text[l_text] = 0;
    br->text_len = (size_t)l_text;
    if (bam_gz_read_exact(&br->gz, b4, 4) < 0) return -1;
    br->n_ref = (int32_t)rd_u32le(b4);
    if (br->n_ref < 0) return -1;
    br->refs = (BamRef *)calloc((size_t)br->n_ref, sizeof(BamRef));
    if (!br->refs) return -1;
    for (int i = 0; i < br->n_ref; i++) {
        if (bam_gz_read_exact(&br->gz, b4, 4) < 0) return -1;
        int32_t l_name = (int32_t)rd_u32le(b4);
        if (l_name <= 0) return -1;
        char *name = (char *)malloc((size_t)l_name + 1);
        if (!name) return -1;
        if (bam_gz_read_exact(&br->gz, name, (size_t)l_name) < 0) { free(name); return -1; }
        name[l_name] = 0;
        if (bam_gz_read_exact(&br->gz, b4, 4) < 0) { free(name); return -1; }
        br->refs[i].name = name;
        br->refs[i].len = (int64_t)rd_u32le(b4);
    }
    /* Parse @SQ lines for M5/UR */
    char *p = br->text;
    while (p && *p) {
        char *nl = strchr(p, '\n');
        size_t ll = nl ? (size_t)(nl - p) : strlen(p);
        if (ll > 4 && strncmp(p, "@SQ\t", 4) == 0) {
            char sn[1024] = {0};
            const char *q = p + 4;
            while (q < p + ll) {
                if (q + 3 <= p + ll && q[0] == 'S' && q[1] == 'N' && q[2] == ':') {
                    const char *v = q + 3;
                    const char *e = v;
                    while (e < p + ll && *e != '\t') e++;
                    size_t n = (size_t)(e - v);
                    if (n < sizeof(sn)) { memcpy(sn, v, n); sn[n] = 0; }
                    break;
                }
                while (q < p + ll && *q != '\t') q++;
                if (q < p + ll) q++;
            }
            if (sn[0]) {
                for (int i = 0; i < br->n_ref; i++) {
                    if (strcmp(br->refs[i].name, sn) == 0) {
                        parse_sq_line(p, &br->refs[i]);
                        break;
                    }
                }
            }
        }
        if (!nl) break;
        p = nl + 1;
    }
    return 0;
}

static void bam_close(BamReader *br) {
    bam_gz_close(&br->gz);
    free(br->text);
    for (int i = 0; i < br->n_ref; i++) { free(br->refs[i].name); free(br->refs[i].ur); }
    free(br->refs);
    memset(br, 0, sizeof(*br));
}

static int bam_read_record(BamReader *br, BamRec *r) {
    memset(r, 0, sizeof(*r));
    uint8_t b4[4];
    int n = bam_gz_read(&br->gz, b4, 4);
    if (n == 0) return 0; /* EOF */
    if (n != 4) return -1;
    int32_t block_size = (int32_t)rd_u32le(b4);
    if (block_size < 32) return -1;
    uint8_t *raw = (uint8_t *)malloc((size_t)block_size);
    if (!raw) return -1;
    if (bam_gz_read_exact(&br->gz, raw, (size_t)block_size) < 0) { free(raw); return -1; }
    const uint8_t *p = raw;
    r->refID = (int32_t)rd_u32le(p); p += 4;
    r->pos = (int32_t)rd_u32le(p); p += 4;
    uint8_t l_read_name = *p++;
    r->mapq = *p++;
    p += 2; /* bin */
    uint16_t n_cigar = (uint16_t)(p[0] | (p[1] << 8)); p += 2;
    r->flag = (int32_t)(p[0] | (p[1] << 8)); p += 2;
    r->l_seq = (int32_t)rd_u32le(p); p += 4;
    r->next_refID = (int32_t)rd_u32le(p); p += 4;
    r->next_pos = (int32_t)rd_u32le(p); p += 4;
    r->tlen = (int32_t)rd_u32le(p); p += 4;
    if (l_read_name == 0 || p + l_read_name > raw + block_size) { free(raw); return -1; }
    int ql = l_read_name;
    while (ql > 0 && p[ql - 1] == 0) ql--;
    if (ql == 0 || memchr(p, 0, (size_t)ql) != NULL) { free(raw); return -1; }
    r->qname = (char *)malloc((size_t)ql + 1);
    if (!r->qname) { free(raw); return -1; }
    memcpy(r->qname, p, (size_t)ql);
    r->qname[ql] = 0;
    r->qname_len = ql;
    p += l_read_name;
    r->n_cigar = n_cigar;
    if (p + (size_t)n_cigar * 4 > raw + block_size) { free(raw); return -1; }
    r->cigar = (uint32_t *)malloc((size_t)n_cigar * 4 + 4);
    if (!r->cigar) { free(raw); return -1; }
    for (int i = 0; i < n_cigar; i++) { r->cigar[i] = rd_u32le(p); p += 4; }
    size_t seq_bytes = (size_t)(r->l_seq + 1) / 2;
    if (p + seq_bytes + (size_t)r->l_seq > raw + block_size) { free(raw); return -1; }
    static const char nib2base[17] = "=ACMGRSVTWYHKDBN";
    if (r->l_seq > 0) {
        r->seq = (uint8_t *)malloc((size_t)r->l_seq);
        if (!r->seq) { free(raw); return -1; }
        for (int i = 0; i < r->l_seq; i++) {
            uint8_t c = p[i / 2];
            int nib = (i & 1) ? (c & 15) : (c >> 4);
            r->seq[i] = (uint8_t)nib2base[nib];
        }
    }
    p += seq_bytes;
    if (r->l_seq > 0) {
        r->qual = (uint8_t *)malloc((size_t)r->l_seq);
        if (!r->qual) { free(raw); return -1; }
        memcpy(r->qual, p, (size_t)r->l_seq);
    }
    p += r->l_seq;
    r->aux_len = (int)(raw + block_size - p);
    if (r->aux_len > 0) {
        r->aux = (uint8_t *)malloc((size_t)r->aux_len);
        if (!r->aux) { free(raw); return -1; }
        memcpy(r->aux, p, (size_t)r->aux_len);
    }
    free(raw);
    return 1;
}

/* ------------------------------------------------------------------ */
/* CRAM writer                                                        */
/* ------------------------------------------------------------------ */

enum {
    DS_BF = 0, DS_CF, DS_RL, DS_AP, DS_RG, DS_MF, DS_NS, DS_NP, DS_TS, DS_TL,
    DS_FN, DS_FC, DS_FP, DS_BS, DS_IN, DS_DL, DS_BA, DS_BB, DS_MQ, DS_RN,
    DS_QS, DS_RI, DS_SC, DS_HC, DS_RS, DS_PD, DS_QQ, DS_NF, DS_TC, DS_TN,
    DS_BB_LEN, DS_BB_VAL, DS_MAX
};

static const char *ds_key[DS_MAX] = {
    "BF","CF","RL","AP","RG","MF","NS","NP","TS","TL",
    "FN","FC","FP","BS","IN","DL","BA","BB","MQ","RN",
    "QS","RI","SC","HC","RS","PD","QQ","NF","TC","TN","BB","BB"
};

static const int ds_block_id[DS_MAX] = {
    1,2,3,4,5,6,7,8,9,10,
    11,12,13,14,15,16,17,18,20,21,
    22,23,24,25,26,27,28,0,0,0,18,19
};

static int ds_is_int(int ds) {
    switch (ds) {
    case DS_BF: case DS_CF: case DS_RL: case DS_AP: case DS_RG:
    case DS_MF: case DS_NS: case DS_NP: case DS_TS: case DS_TL:
    case DS_FN: case DS_FP: case DS_DL: case DS_MQ: case DS_RI:
    case DS_HC: case DS_RS: case DS_PD:
        return 1;
    default:
        return 0;
    }
}

typedef struct {
    Buf buf;
    int count;
    int all_same;
    int32_t first;
} IntSeries;

static void int_series_add(IntSeries *s, int32_t v) {
    if (s->count == 0) { s->first = v; s->all_same = 1; }
    else if (v != s->first) s->all_same = 0;
    s->count++;
    itf8_put(&s->buf, v);
}

typedef struct {
    uint8_t key[3];
    Buf data;
    int count;
    int block_id;
} TagBlock;

typedef struct {
    Buf td;
    int *off;
    int *len;
    int n;
    int cap;
} TagDict;

static int tagdict_find_or_add(TagDict *d, const uint8_t *list, int list_len) {
    for (int i = 0; i < d->n; i++) {
        if (d->len[i] == list_len && memcmp(d->td.data + d->off[i], list, (size_t)list_len) == 0)
            return i;
    }
    if (d->n == d->cap) {
        int nc = d->cap ? d->cap * 2 : 16;
        int *no = (int *)realloc(d->off, (size_t)nc * sizeof(int));
        if (!no) return -1;
        d->off = no;
        int *nl = (int *)realloc(d->len, (size_t)nc * sizeof(int));
        if (!nl) return -1;
        d->len = nl;
        d->cap = nc;
    }
    int idx = d->n++;
    d->off[idx] = (int)d->td.len;
    d->len[idx] = list_len;
    if (buf_put(&d->td, list, (size_t)list_len) < 0) return -1;
    return idx;
}

static TagBlock *tagblock_find_or_add(TagBlock **blocks, int *nblocks, const uint8_t key[3]) {
    for (int i = 0; i < *nblocks; i++) {
        if (memcmp((*blocks)[i].key, key, 3) == 0) return &(*blocks)[i];
    }
    TagBlock *nb = (TagBlock *)realloc(*blocks, (size_t)(*nblocks + 1) * sizeof(TagBlock));
    if (!nb) return NULL;
    *blocks = nb;
    TagBlock *b = &(*blocks)[*nblocks];
    memset(b, 0, sizeof(*b));
    memcpy(b->key, key, 3);
    b->block_id = 1000 + *nblocks;
    (*nblocks)++;
    return b;
}

static int aux_elem_size(uint8_t subtype) {
    switch (subtype) {
    case 'c': case 'C': return 1;
    case 's': case 'S': return 2;
    case 'i': case 'I': case 'f': return 4;
    default: return 0;
    }
}

/* Encode codecs into a Buf (used for DS and TE maps). */
static void enc_external(Buf *b, int block_id) {
    itf8_put(b, 1);
    Buf p; buf_init(&p);
    itf8_put(&p, block_id);
    itf8_put(b, (int32_t)p.len);
    buf_put(b, p.data, p.len);
    buf_free(&p);
}

static void enc_huffman_const(Buf *b, int32_t val) {
    itf8_put(b, 3);
    Buf p; buf_init(&p);
    itf8_put(&p, 1);
    itf8_put(&p, val);
    itf8_put(&p, 1);
    itf8_put(&p, 0);
    itf8_put(b, (int32_t)p.len);
    buf_put(b, p.data, p.len);
    buf_free(&p);
}

static void enc_byte_array_stop(Buf *b, uint8_t stop, int block_id) {
    itf8_put(b, 5);
    Buf p; buf_init(&p);
    buf_putc(&p, stop);
    itf8_put(&p, block_id);
    itf8_put(b, (int32_t)p.len);
    buf_put(b, p.data, p.len);
    buf_free(&p);
}

static void enc_byte_array_len(Buf *b, const Buf *len_enc, const Buf *val_enc) {
    itf8_put(b, 4);
    Buf p; buf_init(&p);
    buf_put(&p, len_enc->data, len_enc->len);
    buf_put(&p, val_enc->data, val_enc->len);
    itf8_put(b, (int32_t)p.len);
    buf_put(b, p.data, p.len);
    buf_free(&p);
}

static int sub_code(char ref, char read) {
    /* CRAM default substitution matrix: rows A,C,G,T,N; codes 0..3. */
    if (ref == 'A') { if (read == 'C') return 0; if (read == 'G') return 1; if (read == 'T') return 2; if (read == 'N') return 3; }
    if (ref == 'C') { if (read == 'G') return 0; if (read == 'T') return 1; if (read == 'A') return 2; if (read == 'N') return 3; }
    if (ref == 'G') { if (read == 'C') return 0; if (read == 'A') return 1; if (read == 'T') return 2; if (read == 'N') return 3; }
    if (ref == 'T') { if (read == 'G') return 0; if (read == 'C') return 1; if (read == 'A') return 2; if (read == 'N') return 3; }
    if (ref == 'N') { if (read == 'A') return 0; if (read == 'C') return 1; if (read == 'G') return 2; if (read == 'T') return 3; }
    return -1;
}

static int is_acgtn(char c) {
    return c == 'A' || c == 'C' || c == 'G' || c == 'T' || c == 'N';
}

static int64_t cigar_ref_len(const BamRec *r) {
    int64_t len = 0;
    for (int i = 0; i < r->n_cigar; i++) {
        int op = (int)(r->cigar[i] & 0xf);
        int l = (int)(r->cigar[i] >> 4);
        if (op == 0 || op == 2 || op == 3 || op == 7 || op == 8) len += l;
    }
    return len;
}

static int64_t cigar_query_len(const BamRec *r) {
    int64_t len = 0;
    for (int i = 0; i < r->n_cigar; i++) {
        int op = (int)(r->cigar[i] & 0xf);
        int l = (int)(r->cigar[i] >> 4);
        if (op == 0 || op == 1 || op == 4 || op == 7 || op == 8) len += l;
    }
    return len;
}

typedef struct {
    int content_id;
    int content_type;
    Buf data;      /* uncompressed */
    Buf comp;      /* compressed */
    int method;
} OutBlock;

static void outblock_free(OutBlock *b) {
    buf_free(&b->data);
    buf_free(&b->comp);
}

static int outblock_prepare(OutBlock *b, int content_id, int content_type, int level, int mode) {
    b->content_id = content_id;
    b->content_type = content_type;
    buf_init(&b->comp);
    b->method = 0;
    if (content_type == 4) {
        int emode = mode;
        if (mode == 0) {
            switch (content_id) {
            case 22: case 13: case 12: case 14: case 16: case 17:
                emode = 2;
                break;
            default:
                break;
            }
        }
        if (cram_compress_block(b->data.data, b->data.len, level, emode, content_id, &b->comp, &b->method) < 0)
            return -1;
    } else {
        b->method = CRAM_METHOD_RAW;
        if (buf_put(&b->comp, b->data.data, b->data.len) < 0) return -1;
    }
    return 0;
}

static int write_block(FILE *out, OutBlock *b) {
    Buf hdr; buf_init(&hdr);
    buf_putc(&hdr, (uint8_t)b->method);
    buf_putc(&hdr, (uint8_t)b->content_type);
    itf8_put(&hdr, b->content_id);
    itf8_put(&hdr, (int32_t)b->comp.len);
    itf8_put(&hdr, (int32_t)b->data.len);
    uint32_t c = crc32_buf(hdr.data, hdr.len);
    if (b->comp.len) c = cram_crc32(c, b->comp.data, b->comp.len);
    int rc = 0;
    if (fwrite(hdr.data, 1, hdr.len, out) != hdr.len) rc = -1;
    if (b->comp.len && fwrite(b->comp.data, 1, b->comp.len, out) != b->comp.len) rc = -1;
    uint8_t cb[4] = { (uint8_t)c, (uint8_t)(c >> 8), (uint8_t)(c >> 16), (uint8_t)(c >> 24) };
    if (fwrite(cb, 1, 4, out) != 4) rc = -1;
    buf_free(&hdr);
    return rc;
}

static size_t block_total_size(OutBlock *b) {
    Buf hdr; buf_init(&hdr);
    buf_putc(&hdr, (uint8_t)b->method);
    buf_putc(&hdr, (uint8_t)b->content_type);
    itf8_put(&hdr, b->content_id);
    itf8_put(&hdr, (int32_t)b->comp.len);
    itf8_put(&hdr, (int32_t)b->data.len);
    size_t sz = hdr.len + b->comp.len + 4;
    buf_free(&hdr);
    return sz;
}

static int write_container_header(FILE *out, int32_t length, int32_t ref_id, int32_t start,
                                  int32_t span, int32_t nrec, int64_t rcount, int64_t bases,
                                  int32_t nblocks, const int32_t *landmarks, int nlandmarks) {
    Buf h; buf_init(&h);
    buf_put_u32le(&h, (uint32_t)length);
    itf8_put(&h, ref_id);
    itf8_put(&h, start);
    itf8_put(&h, span);
    itf8_put(&h, nrec);
    ltf8_put(&h, rcount);
    ltf8_put(&h, bases);
    itf8_put(&h, nblocks);
    itf8_put(&h, nlandmarks);
    for (int i = 0; i < nlandmarks; i++) itf8_put(&h, landmarks[i]);
    uint32_t c = crc32_buf(h.data, h.len);
    uint8_t cb[4] = { (uint8_t)c, (uint8_t)(c >> 8), (uint8_t)(c >> 16), (uint8_t)(c >> 24) };
    int rc = 0;
    if (fwrite(h.data, 1, h.len, out) != h.len) rc = -1;
    if (fwrite(cb, 1, 4, out) != 4) rc = -1;
    buf_free(&h);
    return rc;
}

static const uint8_t EOF_CONTAINER[38] = {
    0x0f,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0x0f,0xe0,0x45,0x4f,0x46,0x00,0x00,0x00,
    0x00,0x01,0x00,0x05,0xbd,0xd9,0x4f,0x00,0x01,0x00,0x06,0x06,0x01,0x00,0x01,0x00,
    0x01,0x00,0xee,0x63,0x01,0x4b
};

typedef struct {
    IntSeries is[DS_MAX];
    Buf bs[DS_MAX];
    TagBlock *tags;
    int ntags;
    TagDict td;
    int n_features_total;
    int has_x, has_in, has_sc, has_dl, has_rs, has_pd, has_hc, has_bb;
} SliceData;

static void slice_data_init(SliceData *sd) {
    memset(sd, 0, sizeof(*sd));
    for (int i = 0; i < DS_MAX; i++) { buf_init(&sd->is[i].buf); buf_init(&sd->bs[i]); }
    buf_init(&sd->td.td);
}

static void slice_data_free(SliceData *sd) {
    for (int i = 0; i < DS_MAX; i++) { buf_free(&sd->is[i].buf); buf_free(&sd->bs[i]); }
    for (int i = 0; i < sd->ntags; i++) buf_free(&sd->tags[i].data);
    free(sd->tags);
    buf_free(&sd->td.td);
    free(sd->td.off);
    free(sd->td.len);
}

static void add_feature(SliceData *sd, int32_t *prev_pos, int pos1, char code) {
    int32_t delta = pos1 - *prev_pos;
    *prev_pos = pos1;
    buf_putc(&sd->bs[DS_FC], (uint8_t)code);
    int_series_add(&sd->is[DS_FP], delta);
    sd->n_features_total++;
    switch (code) {
    case 'X': sd->has_x = 1; break;
    case 'I': sd->has_in = 1; break;
    case 'S': sd->has_sc = 1; break;
    case 'D': sd->has_dl = 1; break;
    case 'N': sd->has_rs = 1; break;
    case 'P': sd->has_pd = 1; break;
    case 'H': sd->has_hc = 1; break;
    case 'b': sd->has_bb = 1; break;
    }
}

static void md_append_uint(Buf *b, uint32_t v);

static int bam_aux_int_val(const uint8_t *p, uint8_t type, int32_t *out) {
    switch (type) {
    case 'c': *out = (int8_t)p[0]; return 0;
    case 'C': *out = p[0]; return 0;
    case 'A': *out = p[0]; return 0;
    case 's': *out = (int16_t)(uint16_t)(p[0] | (p[1] << 8)); return 0;
    case 'S': *out = (uint16_t)(p[0] | (p[1] << 8)); return 0;
    case 'i': *out = (int32_t)rd_u32le(p); return 0;
    case 'I': *out = (int32_t)rd_u32le(p); return 0;
    default: return -1;
    }
}

static void compute_md_nm(const BamRec *r, const uint8_t *ref, size_t ref_len,
                          Buf *md, uint32_t *nm_out, int *verbatim_out) {
    int verbatim = 0;
    uint32_t nm = 0;
    int32_t md_dist = 0;
    int32_t spos = 0;
    int64_t rpos0 = r->pos;
    for (int ci = 0; ci < r->n_cigar; ci++) {
        int op = (int)(r->cigar[ci] & 0xf);
        int len = (int)(r->cigar[ci] >> 4);
        if (op == 0 || op == 7 || op == 8) {
            for (int k = 0; k < len; k++) {
                int64_t rp = rpos0 + k;
                if (rp < 0 || (size_t)rp >= ref_len) { verbatim = 1; continue; }
                char rb = (char)r->seq[spos + k];
                char fb = (char)ref[rp];
                if (rb == fb) {
                    if (fb == 'N') verbatim = 1;
                    else md_dist++;
                } else {
                    if (!is_acgtn(rb) || !is_acgtn(fb)) {
                        if (!((rb == 'N' && is_acgtn(fb)) || (is_acgtn(rb) && fb == 'N')))
                            verbatim = 1;
                    }
                    md_append_uint(md, (uint32_t)md_dist);
                    buf_putc(md, (uint8_t)fb);
                    md_dist = 0;
                    nm++;
                }
            }
            spos += len;
            rpos0 += len;
        } else if (op == 1) {
            nm += (uint32_t)len;
            spos += len;
        } else if (op == 2) {
            if (rpos0 < 0 || (size_t)(rpos0 + len) > ref_len) {
                verbatim = 1;
            } else {
                md_append_uint(md, (uint32_t)md_dist);
                buf_putc(md, '^');
                buf_put(md, ref + rpos0, (size_t)len);
                md_dist = 0;
            }
            nm += (uint32_t)len;
            rpos0 += len;
        } else if (op == 3) {
            md_dist += len;
            rpos0 += len;
        } else if (op == 4) {
            spos += len;
        }
    }
    md_append_uint(md, (uint32_t)md_dist);
    *nm_out = nm;
    *verbatim_out = verbatim;
}

static int rg_find_id(const char *s, int len, char **rg_ids, int n_rg) {
    for (int i = 0; i < n_rg; i++) {
        if ((int)strlen(rg_ids[i]) == len && memcmp(rg_ids[i], s, (size_t)len) == 0) return i;
    }
    return -1;
}

static int encode_slice_records(SliceData *sd, BamRec *recs, int nrec, int ref_id,
                                const uint8_t *ref, size_t ref_len, int32_t slice_start,
                                char **rg_ids, int n_rg) {
    int32_t last_apos = slice_start;
    for (int ri = 0; ri < nrec; ri++) {
        BamRec *r = &recs[ri];
        int mapped = !(r->flag & 0x4) && r->refID >= 0;
        int32_t rl = r->l_seq > 0 ? r->l_seq : (int32_t)cigar_query_len(r);
        int cf = 0x2; /* detached */
        if (mapped) {
            cf |= 0x1; /* preserve quality scores */
            if (r->l_seq == 0) cf |= 0x8; /* no seq */
        } else {
            cf |= 0x1;
            if (r->l_seq == 0) cf |= 0x8;
        }
        int_series_add(&sd->is[DS_BF], r->flag);
        int_series_add(&sd->is[DS_CF], cf);
        int_series_add(&sd->is[DS_RL], rl);
        int32_t apos1 = mapped ? (r->pos + 1) : 0;
        int_series_add(&sd->is[DS_AP], apos1 - last_apos);
        last_apos = apos1;
        int_series_add(&sd->is[DS_MF], 0);
        int_series_add(&sd->is[DS_NS], r->next_refID);
        int_series_add(&sd->is[DS_NP], (r->next_pos >= 0) ? (r->next_pos + 1) : 0);
        int_series_add(&sd->is[DS_TS], r->tlen);

        /* Read name: name bytes + stop(0), matching htslib's RN block. */
        buf_put(&sd->bs[DS_RN], r->qname, (size_t)r->qname_len);
        buf_putc(&sd->bs[DS_RN], 0);

        /* Compute MD/NM for mapped reads with sequence, to omit matching tags. */
        Buf md; buf_init(&md);
        uint32_t nm = 0;
        int verbatim = 1;
        if (mapped && r->l_seq > 0) {
            verbatim = 0;
            compute_md_nm(r, ref, ref_len, &md, &nm, &verbatim);
        }

        /* Tags */
        int rg_idx = -1;
        Buf taglist; buf_init(&taglist);
        const uint8_t *aux = r->aux;
        int aux_left = r->aux_len;
        while (aux_left >= 3) {
            uint8_t key[3] = { aux[0], aux[1], aux[2] };
            uint8_t type = aux[2];
            int vlen = 0;
            int is_z = 0, is_b = 0, fixed = 0;
            if (type == 'A' || type == 'c' || type == 'C') { fixed = 1; vlen = 1; }
            else if (type == 's' || type == 'S') { fixed = 2; vlen = 2; }
            else if (type == 'i' || type == 'I' || type == 'f') { fixed = 4; vlen = 4; }
            else if (type == 'd') { fixed = 8; vlen = 8; }
            else if (type == 'Z' || type == 'H') {
                is_z = 1;
                const uint8_t *p = aux + 3;
                const uint8_t *end = aux + aux_left;
                while (p < end && *p) p++;
                if (p >= end) { buf_free(&taglist); buf_free(&md); return -1; }
                vlen = (int)(p - (aux + 3)) + 1; /* include NUL */
            } else if (type == 'B') {
                is_b = 1;
                if (aux_left < 8) { buf_free(&taglist); buf_free(&md); return -1; }
                uint8_t sub = aux[3];
                uint32_t count = rd_u32le(aux + 4);
                int es = aux_elem_size(sub);
                if (es == 0) { buf_free(&taglist); buf_free(&md); return -1; }
                uint64_t dl = (uint64_t)count * (uint64_t)es;
                if (dl > (uint64_t)(aux_left - 8)) { buf_free(&taglist); buf_free(&md); return -1; }
                vlen = 5 + (int)dl;
            } else {
                buf_free(&taglist); buf_free(&md); return -1;
            }
            if (3 + vlen > aux_left) { buf_free(&taglist); buf_free(&md); return -1; }

            int skip_tag = 0;
            if (key[0] == 'M' && key[1] == 'D' && key[2] == 'Z' && mapped && r->l_seq > 0 && !verbatim) {
                int slen = vlen - 1;
                if ((size_t)slen == md.len && (slen == 0 || memcmp(md.data, aux + 3, (size_t)slen) == 0))
                    skip_tag = 1;
            } else if (key[0] == 'N' && key[1] == 'M' && mapped && r->l_seq > 0 && !verbatim) {
                int32_t nv = 0;
                if (bam_aux_int_val(aux + 3, type, &nv) == 0 && nv == (int32_t)nm)
                    skip_tag = 1;
            } else if (key[0] == 'R' && key[1] == 'G' && key[2] == 'Z') {
                int ridx = rg_find_id((const char *)(aux + 3), vlen - 1, rg_ids, n_rg);
                if (ridx >= 0) { rg_idx = ridx; skip_tag = 1; }
            }
            if (skip_tag) {
                aux += 3 + vlen;
                aux_left -= 3 + vlen;
                continue;
            }

            buf_put(&taglist, key, 3);
            TagBlock *tb = tagblock_find_or_add(&sd->tags, &sd->ntags, key);
            if (!tb) { buf_free(&taglist); buf_free(&md); return -1; }
            if (is_z) {
                buf_put(&tb->data, aux + 3, (size_t)vlen);
                buf_putc(&tb->data, 0x09);
            } else if (is_b) {
                itf8_put(&tb->data, vlen);
                buf_put(&tb->data, aux + 3, (size_t)vlen);
            } else {
                (void)fixed;
                buf_put(&tb->data, aux + 3, (size_t)vlen);
            }
            tb->count++;
            aux += 3 + vlen;
            aux_left -= 3 + vlen;
        }
        buf_free(&md);
        int_series_add(&sd->is[DS_RG], rg_idx);
        buf_putc(&taglist, 0);
        int tl = tagdict_find_or_add(&sd->td, taglist.data, (int)taglist.len);
        buf_free(&taglist);
        if (tl < 0) return -1;
        int_series_add(&sd->is[DS_TL], tl);

        if (!mapped) {
            /* Unmapped: BA bases + QS array. */
            if (r->l_seq > 0) {
                buf_put(&sd->bs[DS_BA], r->seq, (size_t)r->l_seq);
                buf_put(&sd->bs[DS_QS], r->qual, (size_t)r->l_seq);
            }
            continue;
        }

        /* Mapped read: build features. */
        int32_t prev_pos = 0;
        int32_t spos = 0;
        int64_t rpos0 = r->pos; /* 0-based ref */
        int32_t fn = 0;
        for (int ci = 0; ci < r->n_cigar; ci++) {
            int op = (int)(r->cigar[ci] & 0xf);
            int len = (int)(r->cigar[ci] >> 4);
            if (op == 0 || op == 7 || op == 8) { /* M, =, X */
                if (r->l_seq > 0) {
                    int k = 0;
                    while (k < len) {
                        int32_t rpos = spos + k;
                        char rb = (char)r->seq[rpos];
                        char fb = (rpos0 + k >= 0 && (size_t)(rpos0 + k) < ref_len) ? (char)ref[rpos0 + k] : 'N';
                        if (rb == fb) { k++; continue; }
                        int code = (is_acgtn(rb) && is_acgtn(fb)) ? sub_code(fb, rb) : -1;
                        if (code >= 0) {
                            add_feature(sd, &prev_pos, rpos + 1, 'X');
                            buf_putc(&sd->bs[DS_BS], (uint8_t)code);
                            fn++;
                            k++;
                        } else {
                            /* Coalesce consecutive bases needing verbatim BB. */
                            int start = k;
                            while (k < len) {
                                int32_t rp = spos + k;
                                char rb2 = (char)r->seq[rp];
                                char fb2 = (rpos0 + k >= 0 && (size_t)(rpos0 + k) < ref_len) ? (char)ref[rpos0 + k] : 'N';
                                if (rb2 == fb2) break;
                                int c2 = (is_acgtn(rb2) && is_acgtn(fb2)) ? sub_code(fb2, rb2) : -1;
                                if (c2 >= 0) break;
                                k++;
                            }
                            int blen = k - start;
                            add_feature(sd, &prev_pos, spos + start + 1, 'b');
                            itf8_put(&sd->bs[DS_BB_LEN], blen);
                            for (int j = 0; j < blen; j++) {
                                char rb2 = (char)r->seq[spos + start + j];
                                buf_putc(&sd->bs[DS_BB_VAL], (uint8_t)rb2);
                            }
                            fn++;
                        }
                    }
                }
                spos += len;
                rpos0 += len;
            } else if (op == 1) { /* I */
                if (len == 1) {
                    add_feature(sd, &prev_pos, spos + 1, 'i');
                    char rb = (r->l_seq > 0) ? (char)r->seq[spos] : 'N';
                    buf_putc(&sd->bs[DS_BA], (uint8_t)rb);
                    fn++;
                    spos += 1;
                } else {
                    add_feature(sd, &prev_pos, spos + 1, 'I');
                    for (int j = 0; j < len; j++) {
                        char rb = (r->l_seq > 0) ? (char)r->seq[spos + j] : 'N';
                        buf_putc(&sd->bs[DS_IN], (uint8_t)rb);
                    }
                    buf_putc(&sd->bs[DS_IN], 0);
                    fn++;
                    spos += len;
                }
            } else if (op == 4) { /* S */
                add_feature(sd, &prev_pos, spos + 1, 'S');
                for (int j = 0; j < len; j++) {
                    char rb = (r->l_seq > 0) ? (char)r->seq[spos + j] : 'N';
                    buf_putc(&sd->bs[DS_SC], (uint8_t)rb);
                }
                buf_putc(&sd->bs[DS_SC], 0);
                fn++;
                spos += len;
            } else if (op == 2) { /* D */
                add_feature(sd, &prev_pos, spos + 1, 'D');
                int_series_add(&sd->is[DS_DL], len);
                fn++;
                rpos0 += len;
            } else if (op == 3) { /* N */
                add_feature(sd, &prev_pos, spos + 1, 'N');
                int_series_add(&sd->is[DS_RS], len);
                fn++;
                rpos0 += len;
            } else if (op == 5) { /* H */
                add_feature(sd, &prev_pos, spos + 1, 'H');
                int_series_add(&sd->is[DS_HC], len);
                fn++;
            } else if (op == 6) { /* P */
                add_feature(sd, &prev_pos, spos + 1, 'P');
                int_series_add(&sd->is[DS_PD], len);
                fn++;
            } else {
                return -1;
            }
        }
        int_series_add(&sd->is[DS_FN], fn);
        int_series_add(&sd->is[DS_MQ], r->mapq);
        /* QS array: for NO_SEQ reads, htslib writes 255 for fake_qual bases. */
        if (r->l_seq > 0) {
            buf_put(&sd->bs[DS_QS], r->qual, (size_t)r->l_seq);
        } else {
            for (int32_t j = 0; j < rl; j++) buf_putc(&sd->bs[DS_QS], 255);
        }
    }
    return 0;
}

static int write_slice_container(FILE *out, BamRec *recs, int nrec, int ref_id,
                                 const uint8_t *ref, size_t ref_len, int32_t slice_start,
                                 int32_t slice_span, int64_t record_counter, int64_t bases,
                                 int level, int mode, int64_t *blocks_out,
                                 char **rg_ids, int n_rg) {
    SliceData sd;
    slice_data_init(&sd);
    if (encode_slice_records(&sd, recs, nrec, ref_id, ref, ref_len, slice_start, rg_ids, n_rg) < 0) {
        slice_data_free(&sd);
        return -1;
    }

    /* Build external blocks. */
    OutBlock *blocks = NULL;
    int nblocks = 0;
    int cap_blocks = 0;
    int *content_ids = NULL;
    int n_content_ids = 0;
    int cap_ids = 0;

    /* Helper macro to add an external block. */
#define ADD_BLOCK(cid, bufptr) do { \
        if (nblocks == cap_blocks) { \
            int nc = cap_blocks ? cap_blocks * 2 : 32; \
            OutBlock *nb = (OutBlock *)realloc(blocks, (size_t)nc * sizeof(OutBlock)); \
            if (!nb) goto fail; \
            blocks = nb; cap_blocks = nc; \
        } \
        blocks[nblocks].data = *bufptr; \
        buf_init(bufptr); \
        if (outblock_prepare(&blocks[nblocks], (cid), 4, level, mode) < 0) goto fail; \
        if (n_content_ids == cap_ids) { \
            int nc = cap_ids ? cap_ids * 2 : 32; \
            int *ni = (int *)realloc(content_ids, (size_t)nc * sizeof(int)); \
            if (!ni) goto fail; \
            content_ids = ni; cap_ids = nc; \
        } \
        content_ids[n_content_ids++] = (cid); \
        nblocks++; \
    } while (0)

    /* DS map entries. */
    Buf ds_entries; buf_init(&ds_entries);
    int ds_count = 0;
    for (int ds = 0; ds < DS_MAX; ds++) {
        if (ds == DS_BB_LEN || ds == DS_BB_VAL) continue;
        int has = 0;
        if (ds == DS_BB) has = sd.bs[DS_BB_LEN].len > 0;
        else if (ds_is_int(ds)) has = sd.is[ds].count > 0;
        else has = sd.bs[ds].len > 0;
        if (!has) continue;
        buf_put(&ds_entries, ds_key[ds], 2);
        if (ds_is_int(ds)) {
            if (sd.is[ds].all_same) {
                enc_huffman_const(&ds_entries, sd.is[ds].first);
            } else {
                enc_external(&ds_entries, ds_block_id[ds]);
                ADD_BLOCK(ds_block_id[ds], &sd.is[ds].buf);
            }
        } else if (ds == DS_RN || ds == DS_IN || ds == DS_SC) {
            enc_byte_array_stop(&ds_entries, 0, ds_block_id[ds]);
            ADD_BLOCK(ds_block_id[ds], &sd.bs[ds]);
        } else if (ds == DS_BB) {
            Buf le, ve; buf_init(&le); buf_init(&ve);
            enc_external(&le, ds_block_id[DS_BB_LEN]);
            enc_external(&ve, ds_block_id[DS_BB_VAL]);
            enc_byte_array_len(&ds_entries, &le, &ve);
            buf_free(&le); buf_free(&ve);
            ADD_BLOCK(ds_block_id[DS_BB_LEN], &sd.bs[DS_BB_LEN]);
            ADD_BLOCK(ds_block_id[DS_BB_VAL], &sd.bs[DS_BB_VAL]);
        } else {
            enc_external(&ds_entries, ds_block_id[ds]);
            ADD_BLOCK(ds_block_id[ds], &sd.bs[ds]);
        }
        ds_count++;
    }
    /* FC/FP: only include if features exist. */
    if (sd.n_features_total > 0) {
        /* They were already added in the loop above if non-empty. */
    }

    /* Tag blocks and TE map. */
    Buf te_entries; buf_init(&te_entries);
    int te_count = 0;
    for (int ti = 0; ti < sd.ntags; ti++) {
        TagBlock *tb = &sd.tags[ti];
        uint8_t type = tb->key[2];
        int key = ((int)tb->key[0] << 16) | ((int)tb->key[1] << 8) | (int)tb->key[2];
        itf8_put(&te_entries, key);
        if (type == 'Z' || type == 'H') {
            enc_byte_array_stop(&te_entries, 0x09, tb->block_id);
        } else if (type == 'B') {
            Buf le, ve; buf_init(&le); buf_init(&ve);
            enc_external(&le, tb->block_id);
            enc_external(&ve, tb->block_id);
            enc_byte_array_len(&te_entries, &le, &ve);
            buf_free(&le); buf_free(&ve);
        } else {
            int sz = 0;
            if (type == 'A' || type == 'c' || type == 'C') sz = 1;
            else if (type == 's' || type == 'S') sz = 2;
            else if (type == 'i' || type == 'I' || type == 'f') sz = 4;
            else if (type == 'd') sz = 8;
            else goto fail;
            Buf le; buf_init(&le);
            enc_huffman_const(&le, sz);
            Buf ve; buf_init(&ve);
            enc_external(&ve, tb->block_id);
            enc_byte_array_len(&te_entries, &le, &ve);
            buf_free(&le); buf_free(&ve);
        }
        ADD_BLOCK(tb->block_id, &tb->data);
        te_count++;
    }

    /* Compression header block. */
    Buf pm_entries; buf_init(&pm_entries);
    int pm_count = 0;
    buf_put(&pm_entries, "RN", 2); buf_putc(&pm_entries, 1); pm_count++;
    buf_put(&pm_entries, "AP", 2); buf_putc(&pm_entries, 1); pm_count++;
    buf_put(&pm_entries, "RR", 2); buf_putc(&pm_entries, ref_id >= 0 ? 1 : 0); pm_count++;
    buf_put(&pm_entries, "SM", 2);
    { static const uint8_t sm[5] = {0x1b,0x87,0x4b,0x93,0x1b}; buf_put(&pm_entries, sm, 5); }
    pm_count++;
    buf_put(&pm_entries, "TD", 2);
    itf8_put(&pm_entries, (int32_t)sd.td.td.len);
    buf_put(&pm_entries, sd.td.td.data, sd.td.td.len);
    pm_count++;

    Buf comp_hdr; buf_init(&comp_hdr);
    {
        Buf tmp; buf_init(&tmp);
        itf8_put(&tmp, pm_count);
        buf_put(&tmp, pm_entries.data, pm_entries.len);
        itf8_put(&comp_hdr, (int32_t)tmp.len);
        buf_put(&comp_hdr, tmp.data, tmp.len);
        buf_free(&tmp);
    }
    {
        Buf tmp; buf_init(&tmp);
        itf8_put(&tmp, ds_count);
        buf_put(&tmp, ds_entries.data, ds_entries.len);
        itf8_put(&comp_hdr, (int32_t)tmp.len);
        buf_put(&comp_hdr, tmp.data, tmp.len);
        buf_free(&tmp);
    }
    {
        Buf tmp; buf_init(&tmp);
        itf8_put(&tmp, te_count);
        buf_put(&tmp, te_entries.data, te_entries.len);
        itf8_put(&comp_hdr, (int32_t)tmp.len);
        buf_put(&comp_hdr, tmp.data, tmp.len);
        buf_free(&tmp);
    }
    buf_free(&pm_entries); buf_free(&ds_entries); buf_free(&te_entries);

    /* Slice header block. */
    Buf slice_hdr; buf_init(&slice_hdr);
    itf8_put(&slice_hdr, ref_id);
    itf8_put(&slice_hdr, slice_start);
    itf8_put(&slice_hdr, slice_span);
    itf8_put(&slice_hdr, nrec);
    ltf8_put(&slice_hdr, record_counter);
    itf8_put(&slice_hdr, 1 + n_content_ids); /* core + external blocks */
    itf8_put(&slice_hdr, n_content_ids);
    for (int i = 0; i < n_content_ids; i++) itf8_put(&slice_hdr, content_ids[i]);
    itf8_put(&slice_hdr, -1); /* ref_base_id */
    uint8_t md5[16] = {0};
    if (ref_id >= 0 && ref && slice_span > 0) {
        MD5Ctx mc; md5_init(&mc);
        size_t off = (size_t)(slice_start - 1);
        size_t avail = (off < ref_len) ? (ref_len - off) : 0;
        size_t n = (size_t)slice_span;
        if (n > avail) n = avail;
        md5_update(&mc, ref + off, n);
        md5_final(&mc, md5);
    }
    buf_put(&slice_hdr, md5, 16);

    /* Assemble blocks: compression header, slice header, core, external. */
    OutBlock *all = (OutBlock *)calloc((size_t)(3 + nblocks), sizeof(OutBlock));
    if (!all) goto fail;
    all[0].content_id = 0; all[0].content_type = 1; all[0].data = comp_hdr; buf_init(&comp_hdr);
    if (outblock_prepare(&all[0], 0, 1, level, mode) < 0) { free(all); goto fail; }
    all[1].content_id = 0; all[1].content_type = 2; all[1].data = slice_hdr; buf_init(&slice_hdr);
    if (outblock_prepare(&all[1], 0, 2, level, mode) < 0) { free(all); goto fail; }
    all[2].content_id = 0; all[2].content_type = 5; /* core, empty */
    if (outblock_prepare(&all[2], 0, 5, level, mode) < 0) { free(all); goto fail; }
    for (int i = 0; i < nblocks; i++) all[3 + i] = blocks[i];
    int total_blocks = 3 + nblocks;
    size_t comp_hdr_size = block_total_size(&all[0]);
    size_t total_len = 0;
    for (int i = 0; i < total_blocks; i++) total_len += block_total_size(&all[i]);
    int32_t landmark = (int32_t)comp_hdr_size;
    if (write_container_header(out, (int32_t)total_len, ref_id, slice_start, slice_span, nrec,
                               record_counter, bases, total_blocks, &landmark, 1) < 0) {
        for (int i = 0; i < total_blocks; i++) outblock_free(&all[i]);
        free(all); goto fail;
    }
    for (int i = 0; i < total_blocks; i++) {
        if (write_block(out, &all[i]) < 0) {
            for (int j = i; j < total_blocks; j++) outblock_free(&all[j]);
            free(all); goto fail;
        }
        outblock_free(&all[i]);
    }
    free(all);
    *blocks_out += total_blocks;
    free(blocks); free(content_ids);
    slice_data_free(&sd);
    return 0;

fail:
    for (int i = 0; i < nblocks; i++) outblock_free(&blocks[i]);
    free(blocks); free(content_ids);
    buf_free(&comp_hdr); buf_free(&slice_hdr);
    slice_data_free(&sd);
    return -1;
#undef ADD_BLOCK
}

static int write_header_container(FILE *out, const char *text, size_t text_len, int level) {
    Buf data; buf_init(&data);
    buf_put_u32le(&data, (uint32_t)text_len);
    buf_put(&data, text, text_len);
    OutBlock b;
    memset(&b, 0, sizeof(b));
    b.content_id = 0; b.content_type = 0; b.data = data;
    /* Header block is gzip compressed (method 1). */
    if (cram_compress_block(b.data.data, b.data.len, level, 1, 0, &b.comp, &b.method) < 0) {
        buf_free(&data); return -1;
    }
    size_t total = block_total_size(&b);
    int32_t landmark = 0;
    if (write_container_header(out, (int32_t)total, 0, 0, 0, 0, 0, 0, 1, &landmark, 1) < 0) {
        outblock_free(&b); return -1;
    }
    if (write_block(out, &b) < 0) { outblock_free(&b); return -1; }
    outblock_free(&b);
    return 0;
}

static int parse_rg_ids(const char *text, size_t len, char ***ids_out, int *n_out) {
    char **ids = NULL;
    int n = 0;
    const char *p = text, *end = text + len;
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        const char *line_end = nl ? nl : end;
        if (line_end - p >= 4 && memcmp(p, "@RG\t", 4) == 0) {
            char name[1024] = {0};
            const char *q = p + 4;
            while (q < line_end) {
                const char *tab = memchr(q, '\t', (size_t)(line_end - q));
                const char *fend = tab ? tab : line_end;
                if (fend - q >= 3 && memcmp(q, "ID:", 3) == 0) {
                    size_t nlen = (size_t)(fend - (q + 3));
                    if (nlen >= sizeof(name)) nlen = sizeof(name) - 1;
                    memcpy(name, q + 3, nlen);
                    name[nlen] = 0;
                }
                q = tab ? tab + 1 : line_end;
            }
            char **ni = (char **)realloc(ids, (size_t)(n + 1) * sizeof(char *));
            if (!ni) { for (int i = 0; i < n; i++) free(ids[i]); free(ids); return -1; }
            ids = ni;
            ids[n] = strdup(name);
            if (!ids[n]) { for (int i = 0; i < n; i++) free(ids[i]); free(ids); return -1; }
            n++;
        }
        p = nl ? nl + 1 : end;
    }
    *ids_out = ids;
    *n_out = n;
    return 0;
}

static int cram_encode_stream(FILE *out, const char *out_name, const char *bam_path, const char *ref_path,
                              int level, int mode, int max_records, int max_bases) {
    int64_t t0 = now_ms();
    g_last_records = g_last_bases = g_last_bytes = g_last_containers = g_last_blocks = 0;
    if (level <= 0) level = 6;
    if (max_records <= 0) max_records = 2000;
    if (max_bases <= 0) max_bases = 20000000;

    BamReader br;
    if (bam_open(&br, bam_path) < 0) { fprintf(stderr, "cram_encode: cannot open BAM %s\n", bam_path); return -1; }
    char **rg_ids = NULL;
    int n_rg = 0;
    if (parse_rg_ids(br.text, br.text_len, &rg_ids, &n_rg) < 0) { bam_close(&br); return -1; }
    RefDB refdb;
    if (refdb_open(&refdb, ref_path) < 0) { fprintf(stderr, "cram_encode: cannot open reference %s\n", ref_path); bam_close(&br); for (int i = 0; i < n_rg; i++) free(rg_ids[i]); free(rg_ids); return -1; }

    /* File definition */
    uint8_t def[26];
    memset(def, 0, sizeof(def));
    memcpy(def, "CRAM", 4);
    def[4] = 3; def[5] = 1;
    {
        const char *base = out_name ? strrchr(out_name, '/') : NULL;
        base = base ? base + 1 : (out_name ? out_name : "ontzip.cram");
        size_t bl = strlen(base);
        if (bl > 20) bl = 20;
        memcpy(def + 6, base, bl);
    }
    if (fwrite(def, 1, 26, out) != 26) goto fail;

    if (write_header_container(out, br.text, br.text_len, level) < 0) goto fail;

    BamRec *recs = NULL;
    int nrec = 0, cap_recs = 0;
    int cur_ref = -2;
    int64_t record_counter = 0;
    int64_t total_bases = 0;
    int64_t total_containers = 0;
    int64_t total_blocks = 0;
    int64_t slice_bases = 0;

    for (;;) {
        BamRec r;
        int rc = bam_read_record(&br, &r);
        if (rc < 0) { fprintf(stderr, "cram_encode: BAM read error\n"); goto fail_recs; }
        if (rc == 0) break;
        int flush = 0;
        if (nrec > 0 && r.refID != cur_ref) flush = 1;
        if (nrec >= max_records) flush = 1;
        if (slice_bases >= max_bases) flush = 1;
        if (flush) {
            /* Encode current slice. */
            int32_t start = 0, span = 0;
            const uint8_t *ref = NULL;
            size_t ref_len = 0;
            if (cur_ref >= 0) {
                if (cur_ref >= br.n_ref) { bamrec_free(&r); goto fail_recs; }
                const char *rname = br.refs[cur_ref].name;
                int ridx = refdb_find(&refdb, rname);
                if (ridx < 0) { fprintf(stderr, "cram_encode: reference %s not found in FASTA\n", rname); bamrec_free(&r); goto fail_recs; }
                if (refdb_load(&refdb, ridx) < 0) { fprintf(stderr, "cram_encode: cannot load reference %s\n", rname); bamrec_free(&r); goto fail_recs; }
                ref = refdb.contigs[ridx].seq;
                ref_len = refdb.contigs[ridx].seq_len;
                int64_t min_start = INT64_MAX, max_end = 0;
                for (int i = 0; i < nrec; i++) {
                    int64_t s = recs[i].pos + 1;
                    int64_t e = (int64_t)recs[i].pos + cigar_ref_len(&recs[i]);
                    if (s < min_start) min_start = s;
                    if (e > max_end) max_end = e;
                }
                if (min_start == INT64_MAX) min_start = 1;
                if (max_end > (int64_t)ref_len) max_end = (int64_t)ref_len;
                start = (int32_t)min_start;
                span = (max_end >= min_start) ? (int32_t)(max_end - (min_start - 1)) : 0;
                if (span < 0) span = 0;
            }
            if (write_slice_container(out, recs, nrec, cur_ref, ref, ref_len, start, span,
                                      record_counter, slice_bases, level, mode, &total_blocks,
                                      rg_ids, n_rg) < 0) {
                fprintf(stderr, "cram_encode: slice encode failed\n");
                bamrec_free(&r); goto fail_recs;
            }
            total_containers++;
            record_counter += nrec;
            total_bases += slice_bases;
            for (int i = 0; i < nrec; i++) bamrec_free(&recs[i]);
            nrec = 0; slice_bases = 0;
        }
        if (nrec == cap_recs) {
            int nc = cap_recs ? cap_recs * 2 : 256;
            BamRec *nr = (BamRec *)realloc(recs, (size_t)nc * sizeof(BamRec));
            if (!nr) { bamrec_free(&r); goto fail_recs; }
            recs = nr; cap_recs = nc;
        }
        recs[nrec++] = r;
        cur_ref = r.refID;
        slice_bases += r.l_seq;
    }
    if (nrec > 0) {
        int32_t start = 0, span = 0;
        const uint8_t *ref = NULL;
        size_t ref_len = 0;
        if (cur_ref >= 0) {
            if (cur_ref >= br.n_ref) goto fail_recs;
            const char *rname = br.refs[cur_ref].name;
            int ridx = refdb_find(&refdb, rname);
            if (ridx < 0) { fprintf(stderr, "cram_encode: reference %s not found in FASTA\n", rname); goto fail_recs; }
            if (refdb_load(&refdb, ridx) < 0) goto fail_recs;
            ref = refdb.contigs[ridx].seq;
            ref_len = refdb.contigs[ridx].seq_len;
            int64_t min_start = INT64_MAX, max_end = 0;
            for (int i = 0; i < nrec; i++) {
                int64_t s = recs[i].pos + 1;
                int64_t e = (int64_t)recs[i].pos + cigar_ref_len(&recs[i]);
                if (s < min_start) min_start = s;
                if (e > max_end) max_end = e;
            }
            if (min_start == INT64_MAX) min_start = 1;
            if (max_end > (int64_t)ref_len) max_end = (int64_t)ref_len;
            start = (int32_t)min_start;
            span = (max_end >= min_start) ? (int32_t)(max_end - (min_start - 1)) : 0;
            if (span < 0) span = 0;
        }
        if (write_slice_container(out, recs, nrec, cur_ref, ref, ref_len, start, span,
                                  record_counter, slice_bases, level, mode, &total_blocks,
                                  rg_ids, n_rg) < 0) {
            fprintf(stderr, "cram_encode: final slice encode failed\n");
            goto fail_recs;
        }
        total_containers++;
        record_counter += nrec;
        total_bases += slice_bases;
        for (int i = 0; i < nrec; i++) bamrec_free(&recs[i]);
        nrec = 0;
    }
    free(recs); recs = NULL;

    if (fwrite(EOF_CONTAINER, 1, sizeof(EOF_CONTAINER), out) != sizeof(EOF_CONTAINER)) goto fail;
    fflush(out);
    int64_t bytes = (int64_t)ftello(out);
    if (bytes < 0) bytes = 0;
    g_last_records = record_counter;
    g_last_bases = total_bases;
    g_last_bytes = bytes;
    g_last_containers = total_containers;
    g_last_blocks = total_blocks;
    g_last_ms = now_ms() - t0;
    refdb_free(&refdb);
    bam_close(&br);
    for (int i = 0; i < n_rg; i++) free(rg_ids[i]);
    free(rg_ids);
    return 0;

fail_recs:
    for (int i = 0; i < nrec; i++) bamrec_free(&recs[i]);
    free(recs);
fail:
    refdb_free(&refdb);
    bam_close(&br);
    for (int i = 0; i < n_rg; i++) free(rg_ids[i]);
    free(rg_ids);
    return -1;
}

int cram_encode_file(const char *bam_path, const char *ref_path, const char *out_path,
                     int level, int mode, int max_records, int max_bases) {
    FILE *out = fopen(out_path, "wb");
    if (!out) { fprintf(stderr, "cram_encode: cannot create %s: %s\n", out_path, strerror(errno)); return -1; }
    int rc = cram_encode_stream(out, out_path, bam_path, ref_path, level, mode, max_records, max_bases);
    fclose(out);
    return rc;
}

typedef struct {
    uint8_t *data;
    size_t len;
} CramHandle;

uint64_t cram_encode_handle(const char *bam_path, const char *ref_path, int level, int mode,
                            int max_records, int max_bases) {
    char *buf = NULL;
    size_t len = 0;
    FILE *out = open_memstream(&buf, &len);
    if (!out) return 0;
    int rc = cram_encode_stream(out, "ontzip.cram", bam_path, ref_path, level, mode, max_records, max_bases);
    fclose(out);
    if (rc != 0) { free(buf); return 0; }
    CramHandle *h = (CramHandle *)malloc(sizeof(CramHandle));
    if (!h) { free(buf); return 0; }
    h->data = (uint8_t *)buf;
    h->len = len;
    return (uint64_t)(uintptr_t)h;
}

uint64_t cram_handle_len(uint64_t handle) {
    CramHandle *h = (CramHandle *)(uintptr_t)handle;
    return h ? (uint64_t)h->len : 0;
}

uint64_t cram_handle_copy(uint64_t handle, uint64_t off, uint8_t *dst, size_t cap) {
    CramHandle *h = (CramHandle *)(uintptr_t)handle;
    if (!h || off >= h->len) return 0;
    size_t avail = h->len - (size_t)off;
    size_t take = cap < avail ? cap : avail;
    if (take) memcpy(dst, h->data + off, take);
    return (uint64_t)take;
}

int cram_handle_free(uint64_t handle) {
    CramHandle *h = (CramHandle *)(uintptr_t)handle;
    if (!h) return 0;
    free(h->data);
    free(h);
    return 0;
}

/* ------------------------------------------------------------------ */
/* CRAM reader                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
    int method;
    int content_type;
    int content_id;
    int32_t comp_size;
    int32_t uncomp_size;
    const uint8_t *raw;   /* points into file buffer */
    uint8_t *data;        /* uncompressed bytes (raw or owned) */
    size_t data_len;
    int owns_data;
    size_t idx;           /* byte cursor for external blocks */
    size_t bit_byte;      /* bit cursor for CORE block */
    int bit;
} CBlock;

static void cblock_free(CBlock *b) {
    if (b->owns_data) free(b->data);
    memset(b, 0, sizeof(*b));
}

static int cram_read_block(const uint8_t *buf, size_t len, size_t *pos, CBlock *b) {
    memset(b, 0, sizeof(*b));
    size_t p = *pos;
    if (p + 2 > len) return -1;
    size_t hdr_start = p;
    b->method = buf[p++];
    b->content_type = buf[p++];
    const uint8_t *q = buf + p;
    const uint8_t *end = buf + len;
    int32_t cid = 0, cs = 0, us = 0;
    if (itf8_get(&q, end, &cid) < 0) return -1;
    if (itf8_get(&q, end, &cs) < 0) return -1;
    if (itf8_get(&q, end, &us) < 0) return -1;
    p = (size_t)(q - buf);
    if (cs < 0 || us < 0) return -1;
    if (p + (size_t)cs + 4 > len) return -1;
    b->content_id = cid;
    b->comp_size = cs;
    b->uncomp_size = us;
    b->raw = buf + p;
    uint32_t stored_crc = rd_u32le(buf + p + (size_t)cs);
    uint32_t crc = crc32_buf(buf + hdr_start, p - hdr_start);
    if (cs > 0) crc = cram_crc32(crc, b->raw, (size_t)cs);
    if (crc != stored_crc) {
        fprintf(stderr, "cram_decode: block CRC mismatch at %zu (got %08x want %08x)\n",
                hdr_start, crc, stored_crc);
        return -1;
    }
    if (b->method == CRAM_METHOD_RAW) {
        if (cs != us) return -1;
        b->data = (uint8_t *)b->raw;
        b->data_len = (size_t)us;
        b->owns_data = 0;
    } else {
        Buf tmp; buf_init(&tmp);
        int dr = cram_decompress_block(b->method, b->raw, (size_t)cs, (size_t)us, &tmp);
        if (dr < 0) {
            if (dr == -2) {
                fprintf(stderr, "cram_decode: unsupported block method=%d (archive CRAM codec not implemented or unavailable in this build)\n",
                        b->method);
            } else {
                fprintf(stderr, "cram_decode: block decompress failed method=%d csize=%d usize=%d\n",
                        b->method, cs, us);
            }
            buf_free(&tmp);
            return dr;
        }
        if (tmp.len != (size_t)us) {
            fprintf(stderr, "cram_decode: block size mismatch method=%d got=%zu want=%d\n",
                    b->method, tmp.len, us);
            buf_free(&tmp);
            return -1;
        }
        b->data = tmp.data;
        b->data_len = tmp.len;
        b->owns_data = 1;
    }
    b->idx = 0;
    b->bit_byte = 0;
    b->bit = 7;
    *pos = p + (size_t)cs + 4;
    return 0;
}

typedef struct {
    int32_t length;
    int32_t ref_seq_id;
    int32_t ref_seq_start;
    int32_t ref_seq_span;
    int32_t num_records;
    int64_t record_counter;
    int64_t num_bases;
    int32_t num_blocks;
    int32_t num_landmarks;
    int32_t *landmarks;
    size_t header_start;
    size_t header_end;
    uint32_t crc32;
} CContainer;

static void ccontainer_free(CContainer *c) {
    free(c->landmarks);
    memset(c, 0, sizeof(*c));
}

static int cram_read_container_header(const uint8_t *buf, size_t len, size_t *pos, CContainer *c) {
    memset(c, 0, sizeof(*c));
    size_t p = *pos;
    c->header_start = p;
    if (p + 4 > len) return -1;
    c->length = (int32_t)rd_u32le(buf + p);
    p += 4;
    const uint8_t *q = buf + p;
    const uint8_t *end = buf + len;
    if (itf8_get(&q, end, &c->ref_seq_id) < 0) return -1;
    if (itf8_get(&q, end, &c->ref_seq_start) < 0) return -1;
    if (itf8_get(&q, end, &c->ref_seq_span) < 0) return -1;
    if (itf8_get(&q, end, &c->num_records) < 0) return -1;
    if (ltf8_get(&q, end, &c->record_counter) < 0) return -1;
    if (ltf8_get(&q, end, &c->num_bases) < 0) return -1;
    if (itf8_get(&q, end, &c->num_blocks) < 0) return -1;
    if (itf8_get(&q, end, &c->num_landmarks) < 0) return -1;
    if (c->num_landmarks < 0 || c->num_landmarks > 1000000) return -1;
    if (c->num_landmarks > 0) {
        c->landmarks = (int32_t *)malloc((size_t)c->num_landmarks * sizeof(int32_t));
        if (!c->landmarks) return -1;
        for (int i = 0; i < c->num_landmarks; i++) {
            if (itf8_get(&q, end, &c->landmarks[i]) < 0) return -1;
        }
    }
    p = (size_t)(q - buf);
    if (p + 4 > len) return -1;
    c->crc32 = rd_u32le(buf + p);
    p += 4;
    c->header_end = p;
    uint32_t crc = crc32_buf(buf + c->header_start, (p - 4) - c->header_start);
    if (crc != c->crc32) {
        fprintf(stderr, "cram_decode: container header CRC mismatch at %zu (got %08x want %08x)\n",
                c->header_start, crc, c->crc32);
        return -1;
    }
    if (c->length < 0) return -1;
    if (p + (size_t)c->length > len) return -1;
    *pos = p;
    return 0;
}

/* Codec options */
enum {
    OPT_INT = 0,
    OPT_LONG = 1,
    OPT_BYTE = 2,
    OPT_BYTE_ARRAY = 3,
    OPT_BYTE_ARRAY_BLOCK = 4
};

typedef struct Codec Codec;

typedef struct {
    int32_t symbol;
    int len;
    uint32_t code;
    int p;
} HuffCode;

struct Codec {
    int type;
    int option;
    CBlock *ext_block;
    CBlock *bas_block;
    union {
        struct { int content_id; } ext;
        struct {
            int ncodes;
            HuffCode *codes;
        } huff;
        struct { Codec *len_codec; Codec *val_codec; } bal;
        struct { uint8_t stop; int content_id; } bas;
        struct { int32_t offset; int nbits; } beta;
        struct { int32_t offset; int k; } subexp;
        struct { int32_t offset; } gamma;
    } u;
};

typedef struct {
    uint32_t key;
    Codec *codec;
} TagCodec;

typedef struct {
    int read_names_included;
    int ap_delta;
    int no_ref;
    int qs_seq_orient;
    uint8_t sub_matrix[5][4];
    char **td;
    int ntd;
    Codec *codecs[DS_MAX];
    TagCodec *tag_codecs;
    int n_tag_codecs;
} CompHdr;

static void codec_free(Codec *c) {
    if (!c) return;
    switch (c->type) {
    case 3: free(c->u.huff.codes); break;
    case 4:
        codec_free(c->u.bal.len_codec);
        codec_free(c->u.bal.val_codec);
        break;
    default: break;
    }
    free(c);
}

static void comphdr_free(CompHdr *h) {
    for (int i = 0; i < DS_MAX; i++) codec_free(h->codecs[i]);
    for (int i = 0; i < h->n_tag_codecs; i++) codec_free(h->tag_codecs[i].codec);
    free(h->tag_codecs);
    for (int i = 0; i < h->ntd; i++) free(h->td[i]);
    free(h->td);
    memset(h, 0, sizeof(*h));
}

static int get_bit(CBlock *b) {
    if (b->bit_byte >= b->data_len) return -1;
    int v = (b->data[b->bit_byte] >> b->bit) & 1;
    if (--b->bit < 0) { b->bit = 7; b->bit_byte++; }
    return v;
}

static int get_bits_msb(CBlock *b, int n, uint32_t *out) {
    uint32_t v = 0;
    for (int i = 0; i < n; i++) {
        int bit = get_bit(b);
        if (bit < 0) return -1;
        v = (v << 1) | (uint32_t)bit;
    }
    *out = v;
    return 0;
}

static int get_one_bits_msb(CBlock *b) {
    int n = 0;
    for (;;) {
        int bit = get_bit(b);
        if (bit < 0) return -1;
        if (bit == 0) return n;
        n++;
    }
}

static int get_zero_bits_msb(CBlock *b) {
    int n = 0;
    for (;;) {
        int bit = get_bit(b);
        if (bit < 0) return -1;
        if (bit == 1) return n;
        n++;
    }
}

static CBlock *find_ext_block(CBlock **ext, int n_ext, int content_id) {
    for (int i = 0; i < n_ext; i++) {
        if (ext[i]->content_id == content_id) return ext[i];
    }
    return NULL;
}

static void resolve_codec_blocks(Codec *c, CBlock **ext, int n_ext) {
    if (!c) return;
    if (c->type == 1) c->ext_block = find_ext_block(ext, n_ext, c->u.ext.content_id);
    else if (c->type == 5) c->bas_block = find_ext_block(ext, n_ext, c->u.bas.content_id);
    else if (c->type == 4) {
        resolve_codec_blocks(c->u.bal.len_codec, ext, n_ext);
        resolve_codec_blocks(c->u.bal.val_codec, ext, n_ext);
    }
}

static void resolve_comp_blocks(CompHdr *h, CBlock **ext, int n_ext) {
    for (int i = 0; i < DS_MAX; i++) resolve_codec_blocks(h->codecs[i], ext, n_ext);
    for (int i = 0; i < h->n_tag_codecs; i++) resolve_codec_blocks(h->tag_codecs[i].codec, ext, n_ext);
}

static int decode_int(Codec *c, CBlock *core, CBlock **ext, int n_ext, int32_t *out);
static int decode_byte(Codec *c, CBlock *core, CBlock **ext, int n_ext, uint8_t *out);
static int decode_bytes(Codec *c, CBlock *core, CBlock **ext, int n_ext, Buf *out, int *out_len);

static int huffman_decode_one(Codec *c, CBlock *core, int32_t *sym) {
    if (c->u.huff.ncodes <= 0) return -1;
    HuffCode *codes = c->u.huff.codes;
    if (codes[0].len == 0) { *sym = codes[0].symbol; return 0; }
    int idx = 0;
    uint32_t val = 0;
    int len = 0, last_len = 0;
    for (;;) {
        int dlen = codes[idx].len - last_len;
        if (dlen < 0) return -1;
        for (int i = 0; i < dlen; i++) {
            int bit = get_bit(core);
            if (bit < 0) return -1;
            val = (val << 1) | (uint32_t)bit;
        }
        len += dlen;
        last_len = len;
        int nidx = (int)val - codes[idx].p;
        if (nidx < 0 || nidx >= c->u.huff.ncodes) return -1;
        idx = nidx;
        if (codes[idx].code == val && codes[idx].len == len) {
            *sym = codes[idx].symbol;
            return 0;
        }
    }
}

static int decode_int(Codec *c, CBlock *core, CBlock **ext, int n_ext, int32_t *out) {
    if (!c) return -1;
    switch (c->type) {
    case 1: { /* EXTERNAL */
        CBlock *b = c->ext_block ? c->ext_block : find_ext_block(ext, n_ext, c->u.ext.content_id);
        if (!b) return -1;
        const uint8_t *p = b->data + b->idx;
        const uint8_t *end = b->data + b->data_len;
        int32_t v = 0;
        if (itf8_get(&p, end, &v) < 0) return -1;
        b->idx = (size_t)(p - b->data);
        *out = v;
        return 0;
    }
    case 3: { /* HUFFMAN */
        int32_t sym = 0;
        if (huffman_decode_one(c, core, &sym) < 0) return -1;
        *out = sym;
        return 0;
    }
    case 6: { /* BETA */
        uint32_t v = 0;
        if (c->u.beta.nbits) {
            if (get_bits_msb(core, c->u.beta.nbits, &v) < 0) return -1;
        }
        *out = (int32_t)(v - (uint32_t)c->u.beta.offset);
        return 0;
    }
    case 7: { /* SUBEXP */
        int u = get_one_bits_msb(core);
        if (u < 0) return -1;
        uint32_t val = 0;
        if (u) {
            if (u > 31 - c->u.subexp.k) return -1;
            int tail = u + c->u.subexp.k - 1;
            if (get_bits_msb(core, tail, &val) < 0) return -1;
            val += (uint32_t)1 << (u + c->u.subexp.k - 1);
        } else {
            if (get_bits_msb(core, c->u.subexp.k, &val) < 0) return -1;
        }
        *out = (int32_t)(val - (uint32_t)c->u.subexp.offset);
        return 0;
    }
    case 9: { /* GAMMA */
        int nz = get_zero_bits_msb(core);
        if (nz < 0) return -1;
        uint32_t val = 1;
        for (int i = 0; i < nz; i++) {
            int bit = get_bit(core);
            if (bit < 0) return -1;
            val = (val << 1) | (uint32_t)bit;
        }
        *out = (int32_t)(val - (uint32_t)c->u.gamma.offset);
        return 0;
    }
    default:
        return -1;
    }
}

static int decode_byte(Codec *c, CBlock *core, CBlock **ext, int n_ext, uint8_t *out) {
    if (!c) return -1;
    switch (c->type) {
    case 1: { /* EXTERNAL */
        CBlock *b = c->ext_block ? c->ext_block : find_ext_block(ext, n_ext, c->u.ext.content_id);
        if (!b) return -1;
        if (b->idx >= b->data_len) return -1;
        *out = b->data[b->idx++];
        return 0;
    }
    case 3: { /* HUFFMAN */
        int32_t sym = 0;
        if (huffman_decode_one(c, core, &sym) < 0) return -1;
        *out = (uint8_t)sym;
        return 0;
    }
    case 6: { /* BETA */
        uint32_t v = 0;
        if (c->u.beta.nbits) {
            if (get_bits_msb(core, c->u.beta.nbits, &v) < 0) return -1;
        }
        *out = (uint8_t)(v - (uint32_t)c->u.beta.offset);
        return 0;
    }
    default:
        return -1;
    }
}

static int decode_bytes(Codec *c, CBlock *core, CBlock **ext, int n_ext, Buf *out, int *out_len) {
    if (!c) return -1;
    switch (c->type) {
    case 1: { /* EXTERNAL */
        CBlock *b = c->ext_block ? c->ext_block : find_ext_block(ext, n_ext, c->u.ext.content_id);
        if (!b) return -1;
        int n = *out_len;
        if (n < 0) return -1;
        if (b->idx + (size_t)n > b->data_len) return -1;
        if (n > 0 && buf_put(out, b->data + b->idx, (size_t)n) < 0) return -1;
        b->idx += (size_t)n;
        *out_len = n;
        return 0;
    }
    case 5: { /* BYTE_ARRAY_STOP */
        CBlock *b = c->bas_block ? c->bas_block : find_ext_block(ext, n_ext, c->u.bas.content_id);
        if (!b) return -1;
        if (b->idx >= b->data_len) return -1;
        size_t start = b->idx;
        const uint8_t *stop = (const uint8_t *)memchr(b->data + start, c->u.bas.stop, b->data_len - start);
        if (!stop) return -1;
        int n = (int)(stop - (b->data + start));
        if (n > 0 && buf_put(out, b->data + start, (size_t)n) < 0) return -1;
        b->idx = (size_t)(stop - b->data) + 1;
        *out_len = n;
        return 0;
    }
    case 4: { /* BYTE_ARRAY_LEN */
        int32_t len = 0;
        if (decode_int(c->u.bal.len_codec, core, ext, n_ext, &len) < 0) return -1;
        if (len < 0) return -1;
        int n = len;
        if (decode_bytes(c->u.bal.val_codec, core, ext, n_ext, out, &n) < 0) return -1;
        *out_len = n;
        return 0;
    }
    case 3: { /* HUFFMAN bytes */
        int n = *out_len;
        if (n < 0) return -1;
        for (int i = 0; i < n; i++) {
            int32_t sym = 0;
            if (huffman_decode_one(c, core, &sym) < 0) return -1;
            if (buf_putc(out, (uint8_t)sym) < 0) return -1;
        }
        *out_len = n;
        return 0;
    }
    case 6: { /* BETA bytes */
        int n = *out_len;
        if (n < 0) return -1;
        for (int i = 0; i < n; i++) {
            uint32_t v = 0;
            if (c->u.beta.nbits) {
                if (get_bits_msb(core, c->u.beta.nbits, &v) < 0) return -1;
            }
            if (buf_putc(out, (uint8_t)(v - (uint32_t)c->u.beta.offset)) < 0) return -1;
        }
        *out_len = n;
        return 0;
    }
    default:
        return -1;
    }
}

/* Zero-copy span for EXTERNAL / BYTE_ARRAY_STOP codecs. Returns 0 with *out
   pointing into the block, 1 if the codec needs decoding, -1 on error. */
static int decode_bytes_span(Codec *c, CBlock *core, CBlock **ext, int n_ext,
                             int *n, const uint8_t **out) {
    (void)core;
    if (!c) return -1;
    if (c->type == 1) {
        CBlock *b = c->ext_block ? c->ext_block : find_ext_block(ext, n_ext, c->u.ext.content_id);
        if (!b) return -1;
        int want = *n;
        if (want < 0 || b->idx + (size_t)want > b->data_len) return -1;
        *out = b->data + b->idx;
        b->idx += (size_t)want;
        *n = want;
        return 0;
    }
    if (c->type == 5) {
        CBlock *b = c->bas_block ? c->bas_block : find_ext_block(ext, n_ext, c->u.bas.content_id);
        if (!b || b->idx >= b->data_len) return -1;
        const uint8_t *start = b->data + b->idx;
        const uint8_t *stop = (const uint8_t *)memchr(start, c->u.bas.stop, b->data_len - b->idx);
        if (!stop) return -1;
        *out = start;
        *n = (int)(stop - start);
        b->idx = (size_t)(stop - b->data) + 1;
        return 0;
    }
    return 1;
}

/* Append decoded bytes directly to out without a temporary buffer. */
static int decode_bytes_append(Codec *c, CBlock *core, CBlock **ext, int n_ext,
                               Buf *out, int *out_len) {
    if (!c) return -1;
    switch (c->type) {
    case 1: {
        CBlock *b = c->ext_block ? c->ext_block : find_ext_block(ext, n_ext, c->u.ext.content_id);
        if (!b) return -1;
        int n = *out_len;
        if (n < 0 || b->idx + (size_t)n > b->data_len) return -1;
        if (n > 0 && buf_put(out, b->data + b->idx, (size_t)n) < 0) return -1;
        b->idx += (size_t)n;
        *out_len = n;
        return 0;
    }
    case 5: {
        CBlock *b = c->bas_block ? c->bas_block : find_ext_block(ext, n_ext, c->u.bas.content_id);
        if (!b || b->idx >= b->data_len) return -1;
        const uint8_t *start = b->data + b->idx;
        const uint8_t *stop = (const uint8_t *)memchr(start, c->u.bas.stop, b->data_len - b->idx);
        if (!stop) return -1;
        int n = (int)(stop - start);
        if (n > 0 && buf_put(out, start, (size_t)n) < 0) return -1;
        b->idx = (size_t)(stop - b->data) + 1;
        *out_len = n;
        return 0;
    }
    case 4: {
        int32_t len = 0;
        if (decode_int(c->u.bal.len_codec, core, ext, n_ext, &len) < 0 || len < 0) return -1;
        int n = len;
        if (decode_bytes_append(c->u.bal.val_codec, core, ext, n_ext, out, &n) < 0) return -1;
        *out_len = n;
        return 0;
    }
    case 3: {
        int n = *out_len;
        if (n < 0) return -1;
        if (buf_reserve(out, (size_t)n) < 0) return -1;
        uint8_t *dst = out->data + out->len;
        for (int i = 0; i < n; i++) {
            int32_t sym = 0;
            if (huffman_decode_one(c, core, &sym) < 0) return -1;
            dst[i] = (uint8_t)sym;
        }
        out->len += (size_t)n;
        *out_len = n;
        return 0;
    }
    case 6: {
        int n = *out_len;
        if (n < 0) return -1;
        if (buf_reserve(out, (size_t)n) < 0) return -1;
        uint8_t *dst = out->data + out->len;
        for (int i = 0; i < n; i++) {
            uint32_t v = 0;
            if (c->u.beta.nbits) {
                if (get_bits_msb(core, c->u.beta.nbits, &v) < 0) return -1;
            }
            dst[i] = (uint8_t)(v - (uint32_t)c->u.beta.offset);
        }
        out->len += (size_t)n;
        *out_len = n;
        return 0;
    }
    default:
        return -1;
    }
}

/* Decode bytes into a caller-provided fixed buffer (no allocation). */
static int decode_bytes_into(Codec *c, CBlock *core, CBlock **ext, int n_ext,
                             uint8_t *dst, int *out_len) {
    if (!c) return -1;
    switch (c->type) {
    case 1: {
        CBlock *b = c->ext_block ? c->ext_block : find_ext_block(ext, n_ext, c->u.ext.content_id);
        if (!b) return -1;
        int n = *out_len;
        if (n < 0 || b->idx + (size_t)n > b->data_len) return -1;
        if (n > 0) memcpy(dst, b->data + b->idx, (size_t)n);
        b->idx += (size_t)n;
        *out_len = n;
        return 0;
    }
    case 5: {
        CBlock *b = c->bas_block ? c->bas_block : find_ext_block(ext, n_ext, c->u.bas.content_id);
        if (!b || b->idx >= b->data_len) return -1;
        const uint8_t *start = b->data + b->idx;
        const uint8_t *stop = (const uint8_t *)memchr(start, c->u.bas.stop, b->data_len - b->idx);
        if (!stop) return -1;
        int n = (int)(stop - start);
        if (n > 0) memcpy(dst, start, (size_t)n);
        b->idx = (size_t)(stop - b->data) + 1;
        *out_len = n;
        return 0;
    }
    case 4: {
        int32_t len = 0;
        if (decode_int(c->u.bal.len_codec, core, ext, n_ext, &len) < 0 || len < 0) return -1;
        int n = len;
        if (decode_bytes_into(c->u.bal.val_codec, core, ext, n_ext, dst, &n) < 0) return -1;
        *out_len = n;
        return 0;
    }
    case 3: {
        int n = *out_len;
        if (n < 0) return -1;
        for (int i = 0; i < n; i++) {
            int32_t sym = 0;
            if (huffman_decode_one(c, core, &sym) < 0) return -1;
            dst[i] = (uint8_t)sym;
        }
        *out_len = n;
        return 0;
    }
    case 6: {
        int n = *out_len;
        if (n < 0) return -1;
        for (int i = 0; i < n; i++) {
            uint32_t v = 0;
            if (c->u.beta.nbits) {
                if (get_bits_msb(core, c->u.beta.nbits, &v) < 0) return -1;
            }
            dst[i] = (uint8_t)(v - (uint32_t)c->u.beta.offset);
        }
        *out_len = n;
        return 0;
    }
    default:
        return -1;
    }
}

static int huff_code_sort_cmp(const void *a, const void *b) {
    const HuffCode *x = (const HuffCode *)a;
    const HuffCode *y = (const HuffCode *)b;
    if (x->len != y->len) return x->len - y->len;
    if (x->symbol < y->symbol) return -1;
    if (x->symbol > y->symbol) return 1;
    return 0;
}

static Codec *codec_init(const uint8_t *data, int size, int type, int option) {
    Codec *c = (Codec *)calloc(1, sizeof(Codec));
    if (!c) return NULL;
    c->type = type;
    c->option = option;
    const uint8_t *p = data;
    const uint8_t *end = data + size;
    switch (type) {
    case 1: { /* EXTERNAL */
        int32_t cid = 0;
        if (itf8_get(&p, end, &cid) < 0 || p != end) goto fail;
        c->u.ext.content_id = cid;
        return c;
    }
    case 3: { /* HUFFMAN */
        int32_t ncodes = 0;
        if (itf8_get(&p, end, &ncodes) < 0 || ncodes < 0 || ncodes >= 1000000) goto fail;
        c->u.huff.ncodes = ncodes;
        if (ncodes > 0) {
            c->u.huff.codes = (HuffCode *)calloc((size_t)ncodes, sizeof(HuffCode));
            if (!c->u.huff.codes) goto fail;
        }
        for (int i = 0; i < ncodes; i++) {
            int32_t sym = 0;
            if (itf8_get(&p, end, &sym) < 0) goto fail;
            c->u.huff.codes[i].symbol = sym;
        }
        int32_t count = 0;
        if (itf8_get(&p, end, &count) < 0 || count != ncodes) goto fail;
        int max_len = 0;
        for (int i = 0; i < ncodes; i++) {
            int32_t len = 0;
            if (itf8_get(&p, end, &len) < 0 || len < 0) goto fail;
            c->u.huff.codes[i].len = len;
            if (len > max_len) max_len = len;
        }
        if (p != end || max_len >= ncodes || max_len > 31) goto fail;
        if (ncodes == 0) return c;
        qsort(c->u.huff.codes, (size_t)ncodes, sizeof(HuffCode), huff_code_sort_cmp);
        int32_t val = -1, last_len = 0;
        uint32_t max_val = 0;
        for (int i = 0; i < ncodes; i++) {
            val++;
            if ((uint32_t)val > max_val) goto fail;
            if (c->u.huff.codes[i].len > last_len) {
                val <<= (c->u.huff.codes[i].len - last_len);
                last_len = c->u.huff.codes[i].len;
                max_val = (1u << last_len) - 1u;
            }
            c->u.huff.codes[i].code = (uint32_t)val;
        }
        last_len = 0;
        int j = 0;
        for (int i = 0; i < ncodes; i++) {
            if (c->u.huff.codes[i].len > last_len) {
                j = (int)c->u.huff.codes[i].code - i;
                last_len = c->u.huff.codes[i].len;
            }
            c->u.huff.codes[i].p = j;
        }
        return c;
    }
    case 4: { /* BYTE_ARRAY_LEN */
        int32_t enc = 0, sub = 0;
        if (itf8_get(&p, end, &enc) < 0) goto fail;
        if (itf8_get(&p, end, &sub) < 0 || sub < 0 || p + sub > end) goto fail;
        c->u.bal.len_codec = codec_init(p, sub, enc, OPT_INT);
        if (!c->u.bal.len_codec) goto fail;
        p += sub;
        if (itf8_get(&p, end, &enc) < 0) goto fail;
        if (itf8_get(&p, end, &sub) < 0 || sub < 0 || p + sub > end) goto fail;
        c->u.bal.val_codec = codec_init(p, sub, enc, option);
        if (!c->u.bal.val_codec) goto fail;
        p += sub;
        if (p != end) goto fail;
        return c;
    }
    case 5: { /* BYTE_ARRAY_STOP */
        if (size < 2) goto fail;
        c->u.bas.stop = *p++;
        int32_t cid = 0;
        if (itf8_get(&p, end, &cid) < 0 || p != end) goto fail;
        c->u.bas.content_id = cid;
        return c;
    }
    case 6: { /* BETA */
        int32_t off = 0, nbits = 0;
        if (itf8_get(&p, end, &off) < 0) goto fail;
        if (p < end) {
            if (itf8_get(&p, end, &nbits) < 0) goto fail;
        } else {
            goto fail;
        }
        if (p != end || nbits < 0 || nbits > 32) goto fail;
        c->u.beta.offset = off;
        c->u.beta.nbits = nbits;
        return c;
    }
    case 7: { /* SUBEXP */
        int32_t off = 0, k = 0;
        if (itf8_get(&p, end, &off) < 0) goto fail;
        if (itf8_get(&p, end, &k) < 0 || k < 0 || k > 31) goto fail;
        if (p != end) goto fail;
        c->u.subexp.offset = off;
        c->u.subexp.k = k;
        return c;
    }
    case 9: { /* GAMMA */
        int32_t off = 0;
        if (itf8_get(&p, end, &off) < 0 || p != end) goto fail;
        c->u.gamma.offset = off;
        return c;
    }
    default:
        goto fail;
    }
fail:
    codec_free(c);
    return NULL;
}

static int ds_key_to_id(const uint8_t key[2], int *option) {
    *option = OPT_INT;
    if (key[0] == 'B' && key[1] == 'F') return DS_BF;
    if (key[0] == 'C' && key[1] == 'F') return DS_CF;
    if (key[0] == 'R' && key[1] == 'I') return DS_RI;
    if (key[0] == 'R' && key[1] == 'L') return DS_RL;
    if (key[0] == 'A' && key[1] == 'P') return DS_AP;
    if (key[0] == 'R' && key[1] == 'G') return DS_RG;
    if (key[0] == 'M' && key[1] == 'F') return DS_MF;
    if (key[0] == 'N' && key[1] == 'S') return DS_NS;
    if (key[0] == 'N' && key[1] == 'P') return DS_NP;
    if (key[0] == 'T' && key[1] == 'S') return DS_TS;
    if (key[0] == 'N' && key[1] == 'F') return DS_NF;
    if (key[0] == 'T' && key[1] == 'C') { *option = OPT_BYTE; return DS_TC; }
    if (key[0] == 'T' && key[1] == 'N') return DS_TN;
    if (key[0] == 'F' && key[1] == 'N') return DS_FN;
    if (key[0] == 'F' && key[1] == 'C') { *option = OPT_BYTE; return DS_FC; }
    if (key[0] == 'F' && key[1] == 'P') return DS_FP;
    if (key[0] == 'B' && key[1] == 'S') { *option = OPT_BYTE; return DS_BS; }
    if (key[0] == 'I' && key[1] == 'N') { *option = OPT_BYTE_ARRAY; return DS_IN; }
    if (key[0] == 'S' && key[1] == 'C') { *option = OPT_BYTE_ARRAY; return DS_SC; }
    if (key[0] == 'D' && key[1] == 'L') return DS_DL;
    if (key[0] == 'B' && key[1] == 'A') { *option = OPT_BYTE; return DS_BA; }
    if (key[0] == 'B' && key[1] == 'B') { *option = OPT_BYTE_ARRAY; return DS_BB; }
    if (key[0] == 'R' && key[1] == 'S') return DS_RS;
    if (key[0] == 'P' && key[1] == 'D') return DS_PD;
    if (key[0] == 'H' && key[1] == 'C') return DS_HC;
    if (key[0] == 'M' && key[1] == 'Q') return DS_MQ;
    if (key[0] == 'R' && key[1] == 'N') { *option = OPT_BYTE_ARRAY_BLOCK; return DS_RN; }
    if (key[0] == 'Q' && key[1] == 'S') { *option = OPT_BYTE; return DS_QS; }
    if (key[0] == 'Q' && key[1] == 'Q') { *option = OPT_BYTE_ARRAY; return DS_QQ; }
    if (key[0] == 'T' && key[1] == 'L') return DS_TL;
    return -1;
}

static int parse_compression_header(const uint8_t *data, size_t len, CompHdr *h) {
    memset(h, 0, sizeof(*h));
    h->read_names_included = 0;
    h->ap_delta = 1;
    h->no_ref = 0;
    h->qs_seq_orient = 1;
    /* htslib decoder default (overridden by SM when present). */
    {
        static const char *def = "CGTNAGTNACTNACGNACGT";
        for (int r = 0; r < 5; r++)
            for (int c = 0; c < 4; c++)
                h->sub_matrix[r][c] = (uint8_t)def[r * 4 + c];
    }
    const uint8_t *p = data;
    const uint8_t *end = data + len;
    int32_t map_size = 0, map_count = 0;
    /* Preservation map */
    if (itf8_get(&p, end, &map_size) < 0 || map_size < 0) return -1;
    const uint8_t *map_start = p;
    if (itf8_get(&p, end, &map_count) < 0 || map_count < 0) return -1;
    for (int i = 0; i < map_count; i++) {
        if (end - p < 2) return -1;
        uint8_t k0 = p[0], k1 = p[1];
        p += 2;
        if ((k0 == 'R' && k1 == 'N') || (k0 == 'A' && k1 == 'P') ||
            (k0 == 'R' && k1 == 'R') || (k0 == 'Q' && k1 == 'O') ||
            (k0 == 'M' && k1 == 'I') || (k0 == 'U' && k1 == 'I') ||
            (k0 == 'P' && k1 == 'I')) {
            if (p >= end) return -1;
            uint8_t v = *p++;
            if (k0 == 'R' && k1 == 'N') h->read_names_included = v;
            else if (k0 == 'A' && k1 == 'P') h->ap_delta = v;
            else if (k0 == 'R' && k1 == 'R') h->no_ref = !v;
            else if (k0 == 'Q' && k1 == 'O') h->qs_seq_orient = v;
        } else if (k0 == 'S' && k1 == 'M') {
            if (end - p < 5) return -1;
            const uint8_t *cp = p;
            h->sub_matrix[0][(cp[0] >> 6) & 3] = 'C';
            h->sub_matrix[0][(cp[0] >> 4) & 3] = 'G';
            h->sub_matrix[0][(cp[0] >> 2) & 3] = 'T';
            h->sub_matrix[0][(cp[0] >> 0) & 3] = 'N';
            h->sub_matrix[1][(cp[1] >> 6) & 3] = 'A';
            h->sub_matrix[1][(cp[1] >> 4) & 3] = 'G';
            h->sub_matrix[1][(cp[1] >> 2) & 3] = 'T';
            h->sub_matrix[1][(cp[1] >> 0) & 3] = 'N';
            h->sub_matrix[2][(cp[2] >> 6) & 3] = 'A';
            h->sub_matrix[2][(cp[2] >> 4) & 3] = 'C';
            h->sub_matrix[2][(cp[2] >> 2) & 3] = 'T';
            h->sub_matrix[2][(cp[2] >> 0) & 3] = 'N';
            h->sub_matrix[3][(cp[3] >> 6) & 3] = 'A';
            h->sub_matrix[3][(cp[3] >> 4) & 3] = 'C';
            h->sub_matrix[3][(cp[3] >> 2) & 3] = 'G';
            h->sub_matrix[3][(cp[3] >> 0) & 3] = 'N';
            h->sub_matrix[4][(cp[4] >> 6) & 3] = 'A';
            h->sub_matrix[4][(cp[4] >> 4) & 3] = 'C';
            h->sub_matrix[4][(cp[4] >> 2) & 3] = 'G';
            h->sub_matrix[4][(cp[4] >> 0) & 3] = 'T';
            p += 5;
        } else if (k0 == 'T' && k1 == 'D') {
            int32_t blk_size = 0;
            if (itf8_get(&p, end, &blk_size) < 0 || blk_size < 0 || p + blk_size > end) return -1;
            if (blk_size == 0) {
                h->ntd = 0;
            } else {
                const uint8_t *td = p;
                size_t tdlen = (size_t)blk_size;
                int count = 0;
                size_t i = 0;
                while (i < tdlen) {
                    count++;
                    while (i < tdlen && td[i]) i++;
                    if (i < tdlen) i++;
                }
                h->td = (char **)calloc((size_t)count, sizeof(char *));
                if (!h->td) return -1;
                i = 0;
                int idx = 0;
                while (i < tdlen) {
                    size_t s = i;
                    while (i < tdlen && td[i]) i++;
                    size_t n = i - s;
                    h->td[idx] = (char *)malloc(n + 1);
                    if (!h->td[idx]) return -1;
                    memcpy(h->td[idx], td + s, n);
                    h->td[idx][n] = 0;
                    idx++;
                    if (i < tdlen) i++;
                }
                h->ntd = idx;
            }
            p += blk_size;
        } else {
            if (p >= end) return -1;
            p++;
        }
    }
    if ((size_t)(p - map_start) != (size_t)map_size) {
        fprintf(stderr, "cram_decode: PM size mismatch %zu vs %d\n", (size_t)(p - map_start), map_size);
        return -1;
    }
    /* Record encoding map */
    if (itf8_get(&p, end, &map_size) < 0 || map_size < 0) return -1;
    map_start = p;
    if (itf8_get(&p, end, &map_count) < 0 || map_count < 0) return -1;
    for (int i = 0; i < map_count; i++) {
        if (end - p < 2) return -1;
        uint8_t key[2] = { p[0], p[1] };
        p += 2;
        int32_t encoding = 0, size = 0;
        if (itf8_get(&p, end, &encoding) < 0) return -1;
        if (itf8_get(&p, end, &size) < 0 || size < 0 || p + size > end) return -1;
        if (encoding != 0) {
            int option = OPT_INT;
            int ds = ds_key_to_id(key, &option);
            if (ds >= 0 && ds < DS_MAX) {
                Codec *c = codec_init(p, size, encoding, option);
                if (!c) {
                    fprintf(stderr, "cram_decode: codec init failed for %.2s enc=%d size=%d\n",
                            (const char *)key, encoding, size);
                    return -1;
                }
                codec_free(h->codecs[ds]);
                h->codecs[ds] = c;
            }
        }
        p += size;
    }
    if ((size_t)(p - map_start) != (size_t)map_size) {
        fprintf(stderr, "cram_decode: DS map size mismatch\n");
        return -1;
    }
    /* Tag encoding map */
    if (itf8_get(&p, end, &map_size) < 0 || map_size < 0) return -1;
    map_start = p;
    if (itf8_get(&p, end, &map_count) < 0 || map_count < 0) return -1;
    if (map_count > 0) {
        h->tag_codecs = (TagCodec *)calloc((size_t)map_count, sizeof(TagCodec));
        if (!h->tag_codecs) return -1;
    }
    for (int i = 0; i < map_count; i++) {
        int32_t key = 0, encoding = 0, size = 0;
        if (itf8_get(&p, end, &key) < 0) return -1;
        if (itf8_get(&p, end, &encoding) < 0) return -1;
        if (itf8_get(&p, end, &size) < 0 || size < 0 || p + size > end) return -1;
        Codec *c = codec_init(p, size, encoding, OPT_BYTE_ARRAY_BLOCK);
        if (!c) {
            fprintf(stderr, "cram_decode: tag codec init failed key=%06x enc=%d size=%d\n",
                    key, encoding, size);
            return -1;
        }
        h->tag_codecs[h->n_tag_codecs].key = (uint32_t)key;
        h->tag_codecs[h->n_tag_codecs].codec = c;
        h->n_tag_codecs++;
        p += size;
    }
    if ((size_t)(p - map_start) != (size_t)map_size) {
        fprintf(stderr, "cram_decode: TE map size mismatch\n");
        return -1;
    }
    return 0;
}

static Codec *find_tag_codec(CompHdr *h, uint32_t key) {
    for (int i = 0; i < h->n_tag_codecs; i++) {
        if (h->tag_codecs[i].key == key) return h->tag_codecs[i].codec;
    }
    return NULL;
}

typedef struct {
    int content_type;
    int32_t ref_seq_id;
    int32_t ref_seq_start;
    int32_t ref_seq_span;
    int32_t num_records;
    int64_t record_counter;
    int32_t num_blocks;
    int32_t num_content_ids;
    int32_t *content_ids;
    int32_t ref_base_id;
    uint8_t md5[16];
} SliceHdr;

static void slicehdr_free(SliceHdr *s) {
    free(s->content_ids);
    memset(s, 0, sizeof(*s));
}

static int parse_slice_header(CBlock *b, SliceHdr *s) {
    memset(s, 0, sizeof(*s));
    s->content_type = b->content_type;
    const uint8_t *p = b->data;
    const uint8_t *end = b->data + b->data_len;
    if (b->content_type == 2) {
        if (itf8_get(&p, end, &s->ref_seq_id) < 0) return -1;
        if (itf8_get(&p, end, &s->ref_seq_start) < 0) return -1;
        if (itf8_get(&p, end, &s->ref_seq_span) < 0) return -1;
    } else if (b->content_type == 3) {
        s->ref_seq_id = -1;
        s->ref_seq_start = 0;
        s->ref_seq_span = 0;
    } else {
        return -1;
    }
    if (itf8_get(&p, end, &s->num_records) < 0) return -1;
    if (ltf8_get(&p, end, &s->record_counter) < 0) return -1;
    if (itf8_get(&p, end, &s->num_blocks) < 0) return -1;
    if (itf8_get(&p, end, &s->num_content_ids) < 0) return -1;
    if (s->num_blocks < 1 || s->num_content_ids < 1) return -1;
    s->content_ids = (int32_t *)malloc((size_t)s->num_content_ids * sizeof(int32_t));
    if (!s->content_ids) return -1;
    for (int i = 0; i < s->num_content_ids; i++) {
        if (itf8_get(&p, end, &s->content_ids[i]) < 0) return -1;
    }
    if (b->content_type == 2) {
        if (itf8_get(&p, end, &s->ref_base_id) < 0) return -1;
    } else {
        s->ref_base_id = -1;
    }
    if (end - p < 16) return -1;
    memcpy(s->md5, p, 16);
    return 0;
}

/* Header parsing: @SQ names/lengths and @RG names */
typedef struct {
    char **sq_name;
    int64_t *sq_len;
    int n_sq;
    char **rg_name;
    int n_rg;
} SamHdrInfo;

static void samhdr_free(SamHdrInfo *h) {
    for (int i = 0; i < h->n_sq; i++) free(h->sq_name[i]);
    free(h->sq_name); free(h->sq_len);
    for (int i = 0; i < h->n_rg; i++) free(h->rg_name[i]);
    free(h->rg_name);
    memset(h, 0, sizeof(*h));
}

static int samhdr_parse(const char *text, size_t len, SamHdrInfo *h) {
    memset(h, 0, sizeof(*h));
    const char *p = text;
    const char *end = text + len;
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        const char *line_end = nl ? nl : end;
        if (line_end - p >= 4 && memcmp(p, "@SQ\t", 4) == 0) {
            char name[1024] = {0};
            long long ln = 0;
            const char *q = p + 4;
            while (q < line_end) {
                const char *tab = memchr(q, '\t', (size_t)(line_end - q));
                const char *fend = tab ? tab : line_end;
                if (fend - q >= 3 && memcmp(q, "SN:", 3) == 0) {
                    size_t n = (size_t)(fend - (q + 3));
                    if (n >= sizeof(name)) n = sizeof(name) - 1;
                    memcpy(name, q + 3, n);
                    name[n] = 0;
                } else if (fend - q >= 3 && memcmp(q, "LN:", 3) == 0) {
                    ln = strtoll(q + 3, NULL, 10);
                }
                q = tab ? tab + 1 : line_end;
            }
            char **nn = (char **)realloc(h->sq_name, (size_t)(h->n_sq + 1) * sizeof(char *));
            if (!nn) return -1;
            h->sq_name = nn;
            int64_t *nl2 = (int64_t *)realloc(h->sq_len, (size_t)(h->n_sq + 1) * sizeof(int64_t));
            if (!nl2) return -1;
            h->sq_len = nl2;
            h->sq_name[h->n_sq] = strdup(name);
            h->sq_len[h->n_sq] = (int64_t)ln;
            h->n_sq++;
        } else if (line_end - p >= 4 && memcmp(p, "@RG\t", 4) == 0) {
            char name[1024] = {0};
            const char *q = p + 4;
            while (q < line_end) {
                const char *tab = memchr(q, '\t', (size_t)(line_end - q));
                const char *fend = tab ? tab : line_end;
                if (fend - q >= 3 && memcmp(q, "ID:", 3) == 0) {
                    size_t n = (size_t)(fend - (q + 3));
                    if (n >= sizeof(name)) n = sizeof(name) - 1;
                    memcpy(name, q + 3, n);
                    name[n] = 0;
                }
                q = tab ? tab + 1 : line_end;
            }
            char **nn = (char **)realloc(h->rg_name, (size_t)(h->n_rg + 1) * sizeof(char *));
            if (!nn) return -1;
            h->rg_name = nn;
            h->rg_name[h->n_rg] = strdup(name);
            h->n_rg++;
        }
        p = nl ? nl + 1 : end;
    }
    return 0;
}

/* Record representation */
typedef struct {
    int32_t ref_id;
    int32_t apos;
    int32_t len;
    int32_t mqual;
    int32_t rg;
    int32_t mate_ref_id;
    int32_t mate_pos;
    int32_t mate_line;
    int32_t mate_flags;
    int32_t cram_flags;
    int32_t flags;
    int64_t tlen;
    int64_t explicit_tlen;
    char *name;
    int name_len;
    uint8_t *seq;
    uint8_t *qual;
    int seq_len;
    uint8_t *aux;
    int aux_len;
    uint32_t *cigar;
    int ncigar;
    int32_t aend;
} CRec;

static void crec_free(CRec *r) {
    free(r->name); free(r->seq); free(r->qual); free(r->aux); free(r->cigar);
    memset(r, 0, sizeof(*r));
}

static int crec_add_cigar(CRec *r, int *cap, uint32_t op) {
    if (r->ncigar == *cap) {
        int nc = *cap ? *cap * 2 : 32;
        uint32_t *p = (uint32_t *)realloc(r->cigar, (size_t)nc * sizeof(uint32_t));
        if (!p) return -1;
        r->cigar = p;
        *cap = nc;
    }
    r->cigar[r->ncigar++] = op;
    return 0;
}

static int base_index(uint8_t c) {
    switch (c) {
    case 'A': case 'a': return 0;
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return 4;
    }
}

static void md_append_uint(Buf *b, uint32_t v) {
    if (buf_reserve(b, 16) < 0) return;
    char tmp[16];
    char *p = tmp + sizeof(tmp);
    do { *--p = (char)('0' + (v % 10)); v /= 10; } while (v);
    size_t n = (size_t)(tmp + sizeof(tmp) - p);
    memcpy(b->data + b->len, p, n);
    b->len += n;
}

static void md_add_char(Buf *b, int decode_md, char c, int32_t *md_dist) {
    if (decode_md) {
        md_append_uint(b, (uint32_t)*md_dist);
        buf_putc(b, (uint8_t)c);
    }
    *md_dist = 0;
}

/* Decode sequence/features for one mapped record. */
static int decode_seq_record(CompHdr *h, CBlock *core, CBlock **ext, int n_ext,
                             CRec *cr, const uint8_t *ref, int64_t ref_len,
                             int64_t slice_ref_start, int64_t slice_ref_end,
                             int has_ref, int decode_md, int decode_nm,
                             Buf *md, uint32_t *nm_out, Buf *scratch) {
    int prev_pos = 0;
    int seq_pos = 1;
    int cig_len = 0;
    int cig_op = 0; /* M */
    int64_t ref_pos = (int64_t)cr->apos - 1;
    int cigar_cap = 0;
    int fn = 0;
    int32_t len = cr->len;
    int cf = cr->cram_flags;
    int has_fn = h->codecs[DS_FN] != NULL;
    int has_fc = h->codecs[DS_FC] != NULL;
    int has_fp = h->codecs[DS_FP] != NULL;
    int has_qs = h->codecs[DS_QS] != NULL;
    int preserve = (cf & 0x1) != 0;
    uint32_t nm = 0;
    int32_t md_dist = 0;
    (void)slice_ref_start;

    if (has_qs && !preserve && len > 0) memset(cr->qual, 255, (size_t)len);
    if (has_fn) {
        if (decode_int(h->codecs[DS_FN], core, ext, n_ext, &fn) < 0) return -1;
    } else {
        fn = 0;
    }
    if (!(has_fc || has_fp)) goto no_features;
    for (int f = 0; f < fn; f++) {
        uint8_t op = 0;
        int32_t pos = 0;
        if (has_fc) {
            if (decode_byte(h->codecs[DS_FC], core, ext, n_ext, &op) < 0) return -1;
        }
        if (!has_fp) continue;
        if (decode_int(h->codecs[DS_FP], core, ext, n_ext, &pos) < 0) return -1;
        pos += prev_pos;
        if (pos <= 0) return -1;
        if (len != 0 && pos > len) {
            int32_t valid_end = (op == 'N' || op == 'P' || op == 'H' || op == 'D') ? len + 1 : len;
            if (pos > valid_end) return -1;
        }
        if (pos > seq_pos) {
            int frag_len = pos - seq_pos;
            if (has_ref && ref && cr->ref_id >= 0) {
                if (ref_pos + frag_len > ref_len) {
                    int64_t rlen = ref_len - ref_pos;
                    int64_t avail = len > 0 ? (int64_t)len - (seq_pos - 1) : 0;
                    if (rlen > 0) {
                        int64_t cp = rlen < avail ? rlen : avail;
                        if (cp > 0) memcpy(cr->seq + seq_pos - 1, ref + ref_pos, (size_t)cp);
                        int64_t rem = frag_len - rlen;
                        if (rem > 0 && avail > rlen) {
                            int64_t np = rem < avail - rlen ? rem : avail - rlen;
                            if (np > 0) memset(cr->seq + seq_pos - 1 + rlen, 'N', (size_t)np);
                        }
                    } else if (avail > 0) {
                        int64_t np = frag_len < avail ? frag_len : avail;
                        if (np > 0) memset(cr->seq + seq_pos - 1, 'N', (size_t)np);
                    }
                    if (md_dist >= 0) md_dist += frag_len;
                } else {
                    if (decode_md || decode_nm) {
                        const uint8_t *refp = ref + ref_pos;
                        if (!memchr(refp, 'N', (size_t)frag_len)) {
                            md_dist += frag_len;
                        } else {
                            for (int i = 0; i < frag_len; i++) {
                                if (refp[i] == 'N') {
                                    md_add_char(md, decode_md, 'N', &md_dist);
                                    nm++;
                                } else {
                                    md_dist++;
                                }
                            }
                        }
                    }
                    if (len > 0) {
                        int avail = len - (seq_pos - 1);
                        int cp = frag_len < avail ? frag_len : avail;
                        if (cp > 0) memcpy(cr->seq + seq_pos - 1, ref + ref_pos, (size_t)cp);
                    }
                }
            }
            if (cig_len && cig_op != 0) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            cig_op = 0;
            cig_len += frag_len;
            ref_pos += frag_len;
            seq_pos = pos;
        }
        prev_pos = pos;
        if (!has_fc) goto no_features;
        switch (op) {
        case 'S': {
            if (cig_len) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            int n = len ? len - (pos - 1) : 1;
            if (n < 0) n = 0;
            const uint8_t *sp = NULL;
            int sr = decode_bytes_span(h->codecs[DS_SC], core, ext, n_ext, &n, &sp);
            if (sr < 0) return -1;
            if (sr == 0) {
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->seq + pos - 1, sp, (size_t)n);
            } else {
                scratch->len = 0;
                if (decode_bytes(h->codecs[DS_SC], core, ext, n_ext, scratch, &n) < 0) return -1;
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->seq + pos - 1, scratch->data, (size_t)n);
            }
            if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)n << 4) | 4u) < 0) return -1;
            cig_op = 4;
            seq_pos += n;
            break;
        }
        case 'X': {
            if (cig_len && cig_op != 0) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            uint8_t bs = 0;
            if (decode_byte(h->codecs[DS_BS], core, ext, n_ext, &bs) < 0) return -1;
            if (has_ref && ref && cr->ref_id >= 0 && ref_pos >= 0 && ref_pos < ref_len) {
                uint8_t ref_call = (ref_pos < slice_ref_end) ? ref[ref_pos] : 'N';
                if (len > 0 && pos - 1 < len) cr->seq[pos - 1] = h->sub_matrix[base_index(ref_call)][bs & 3];
                if (decode_md || decode_nm) md_add_char(md, decode_md, (char)ref_call, &md_dist);
            } else {
                if (len > 0 && pos - 1 < len) cr->seq[pos - 1] = h->sub_matrix[4][bs & 3];
                if (decode_md || decode_nm) {
                    if (md_dist >= 0 && decode_md) md_append_uint(md, (uint32_t)md_dist);
                    md_dist = -1;
                    nm--;
                }
            }
            nm++;
            cig_op = 0;
            cig_len++;
            seq_pos++;
            ref_pos++;
            break;
        }
        case 'D': {
            if (cig_len && cig_op != 2) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            int32_t dl = 0;
            if (decode_int(h->codecs[DS_DL], core, ext, n_ext, &dl) < 0 || dl < 0) return -1;
            if (decode_md || decode_nm) {
                if (ref_pos + dl > slice_ref_end) return -1;
                if (md_dist >= 0 && decode_md) md_append_uint(md, (uint32_t)md_dist);
                if (ref_pos + dl <= ref_len) {
                    if (decode_md) {
                        buf_putc(md, '^');
                        if (dl > 0) buf_put(md, ref + ref_pos, (size_t)dl);
                        md_dist = 0;
                    }
                    nm += (uint32_t)dl;
                } else {
                    int64_t avail = ref_len - ref_pos;
                    if (avail < 0) avail = 0;
                    if (decode_md) {
                        buf_putc(md, '^');
                        if (avail > 0) buf_put(md, ref + ref_pos, (size_t)avail);
                        md_append_uint(md, 0);
                    }
                    nm += (uint32_t)(dl - (int32_t)avail);
                    md_dist = -1;
                }
            }
            cig_op = 2;
            cig_len += dl;
            ref_pos += dl;
            break;
        }
        case 'I': {
            if (cig_len && cig_op != 1) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            int n = len ? len - (pos - 1) : 1;
            if (n < 0) n = 0;
            const uint8_t *sp = NULL;
            int sr = decode_bytes_span(h->codecs[DS_IN], core, ext, n_ext, &n, &sp);
            if (sr < 0) return -1;
            if (sr == 0) {
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->seq + pos - 1, sp, (size_t)n);
            } else {
                scratch->len = 0;
                if (decode_bytes(h->codecs[DS_IN], core, ext, n_ext, scratch, &n) < 0) return -1;
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->seq + pos - 1, scratch->data, (size_t)n);
            }
            cig_op = 1;
            cig_len += n;
            seq_pos += n;
            nm += (uint32_t)n;
            break;
        }
        case 'i': {
            if (cig_len && cig_op != 1) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            uint8_t b = 0;
            if (decode_byte(h->codecs[DS_BA], core, ext, n_ext, &b) < 0) return -1;
            if (len > 0 && pos - 1 < len) cr->seq[pos - 1] = b;
            cig_op = 1;
            cig_len++;
            seq_pos++;
            nm++;
            break;
        }
        case 'b': {
            if (cig_len && cig_op != 0) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            int n = len ? len - (pos - 1) : 1;
            if (n < 0) n = 0;
            const uint8_t *sp = NULL;
            int sr = decode_bytes_span(h->codecs[DS_BB], core, ext, n_ext, &n, &sp);
            if (sr < 0) return -1;
            if (sr == 0) {
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->seq + pos - 1, sp, (size_t)n);
            } else {
                scratch->len = 0;
                if (decode_bytes(h->codecs[DS_BB], core, ext, n_ext, scratch, &n) < 0) return -1;
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->seq + pos - 1, scratch->data, (size_t)n);
            }
            if (decode_md || decode_nm) {
                if (md_dist >= 0 && decode_md) md_append_uint(md, (uint32_t)md_dist);
                int x = 0;
                for (; x < n; x++) {
                    if (x && decode_md) md_append_uint(md, 0);
                    if (ref_pos + x >= ref_len || !ref) { md_dist = -1; break; }
                    if (decode_md) buf_putc(md, ref[ref_pos + x]);
                }
                nm += (uint32_t)x;
                md_dist = 0;
            }
            cig_op = 0;
            cig_len += n;
            seq_pos += n;
            ref_pos += n;
            break;
        }
        case 'q': {
            if (cig_len && cig_op != 0) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            if (has_qs && !preserve && len > 0 && cr->qual[0] == 255) memset(cr->qual, 30, (size_t)len);
            int n = len ? len - (pos - 1) : 1;
            if (n < 0) n = 0;
            const uint8_t *sp = NULL;
            int sr = decode_bytes_span(h->codecs[DS_QQ], core, ext, n_ext, &n, &sp);
            if (sr < 0) return -1;
            if (sr == 0) {
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->qual + pos - 1, sp, (size_t)n);
            } else {
                scratch->len = 0;
                if (decode_bytes(h->codecs[DS_QQ], core, ext, n_ext, scratch, &n) < 0) return -1;
                if (len > 0 && pos - 1 + n <= len) memcpy(cr->qual + pos - 1, scratch->data, (size_t)n);
            }
            cig_op = 0;
            break;
        }
        case 'B': {
            if (cig_len && cig_op != 0) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            uint8_t b = 0;
            if (decode_byte(h->codecs[DS_BA], core, ext, n_ext, &b) < 0) return -1;
            if (len > 0 && pos - 1 < len) cr->seq[pos - 1] = b;
            if (decode_md || decode_nm) {
                if (md_dist >= 0 && decode_md) md_append_uint(md, (uint32_t)md_dist);
                if (ref_pos >= ref_len || !ref) {
                    md_dist = -1;
                } else {
                    if (decode_md) buf_putc(md, ref[ref_pos]);
                    nm++;
                    md_dist = 0;
                }
            }
            if (has_qs) {
                if (!preserve && len > 0 && cr->qual[0] == 255) memset(cr->qual, 30, (size_t)len);
                uint8_t qv = 0;
                if (decode_byte(h->codecs[DS_QS], core, ext, n_ext, &qv) < 0) return -1;
                if (len > 0 && pos - 1 < len) cr->qual[pos - 1] = qv;
            }
            cig_op = 0;
            cig_len++;
            seq_pos++;
            ref_pos++;
            break;
        }
        case 'Q': {
            if (has_qs) {
                if (!preserve && len > 0 && cr->qual[0] == 255) memset(cr->qual, 30, (size_t)len);
                uint8_t qv = 0;
                if (decode_byte(h->codecs[DS_QS], core, ext, n_ext, &qv) < 0) return -1;
                if (len > 0 && pos - 1 < len) cr->qual[pos - 1] = qv;
            }
            break;
        }
        case 'H': {
            if (cig_len && cig_op != 5) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            int32_t hc = 0;
            if (decode_int(h->codecs[DS_HC], core, ext, n_ext, &hc) < 0 || hc < 0) return -1;
            cig_op = 5;
            cig_len += hc;
            break;
        }
        case 'P': {
            if (cig_len && cig_op != 6) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            int32_t pd = 0;
            if (decode_int(h->codecs[DS_PD], core, ext, n_ext, &pd) < 0 || pd < 0) return -1;
            cig_op = 6;
            cig_len += pd;
            break;
        }
        case 'N': {
            if (cig_len && cig_op != 3) {
                if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
                cig_len = 0;
            }
            int32_t rs = 0;
            if (decode_int(h->codecs[DS_RS], core, ext, n_ext, &rs) < 0 || rs < 0) return -1;
            cig_op = 3;
            cig_len += rs;
            ref_pos += rs;
            break;
        }
        default:
            fprintf(stderr, "cram_decode: unknown feature op '%c'\n", op);
            return -1;
        }
    }
    if (!has_fc) goto no_features;
no_features:
    if (len >= seq_pos) {
        int rem = len - seq_pos + 1;
        if (has_ref && ref && cr->ref_id >= 0) {
            if (ref_pos + rem > ref_len) {
                int64_t rlen = ref_len - ref_pos;
                int64_t avail = (int64_t)len - (seq_pos - 1);
                if (rlen > 0) {
                    int64_t cp = rlen < avail ? rlen : avail;
                    if (cp > 0) memcpy(cr->seq + seq_pos - 1, ref + ref_pos, (size_t)cp);
                    int64_t rest = rem - rlen;
                    if (rest > 0 && avail > rlen) {
                        int64_t np = rest < avail - rlen ? rest : avail - rlen;
                        if (np > 0) memset(cr->seq + seq_pos - 1 + rlen, 'N', (size_t)np);
                    }
                } else if (avail > 0) {
                    int64_t np = rem < avail ? rem : avail;
                    if (np > 0) memset(cr->seq + seq_pos - 1, 'N', (size_t)np);
                }
                if (md_dist >= 0) md_dist += rem;
            } else {
                if (decode_md || decode_nm) {
                    const uint8_t *refp = ref + ref_pos;
                    if (!memchr(refp, 'N', (size_t)rem)) {
                        md_dist += rem;
                    } else {
                        for (int i = 0; i < rem; i++) {
                            if (refp[i] == 'N') {
                                md_add_char(md, decode_md, 'N', &md_dist);
                                nm++;
                            } else {
                                md_dist++;
                            }
                        }
                    }
                }
                int avail = len - (seq_pos - 1);
                int cp = rem < avail ? rem : avail;
                if (cp > 0) memcpy(cr->seq + seq_pos - 1, ref + ref_pos, (size_t)cp);
            }
            ref_pos += rem;
        } else if (cr->ref_id >= 0) {
            ref_pos += rem;
        }
        if (cig_len && cig_op != 0) {
            if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
            cig_len = 0;
        }
        cig_op = 0;
        cig_len += rem;
    }
skip_cigar:
    if (has_fn && decode_md && md_dist >= 0) md_append_uint(md, (uint32_t)md_dist);
    if (cig_len) {
        if (crec_add_cigar(cr, &cigar_cap, ((uint32_t)cig_len << 4) | (uint32_t)cig_op) < 0) return -1;
    }
    cr->aend = (int32_t)(ref_pos > cr->apos ? ref_pos : cr->apos);
    if (h->codecs[DS_MQ]) {
        if (decode_int(h->codecs[DS_MQ], core, ext, n_ext, &cr->mqual) < 0) return -1;
    } else {
        cr->mqual = 40;
    }
    if (has_qs && preserve) {
        int n = len;
        if (n < 0) n = 0;
        const uint8_t *sp = NULL;
        int sr = decode_bytes_span(h->codecs[DS_QS], core, ext, n_ext, &n, &sp);
        if (sr < 0) return -1;
        if (sr == 0) {
            if (len > 0) {
                if (n >= len) memcpy(cr->qual, sp, (size_t)len);
                else {
                    if (n > 0) memcpy(cr->qual, sp, (size_t)n);
                    memset(cr->qual + n, 255, (size_t)(len - n));
                }
            }
        } else {
            scratch->len = 0;
            if (decode_bytes(h->codecs[DS_QS], core, ext, n_ext, scratch, &n) < 0) return -1;
            if (len > 0) {
                if (n >= len) memcpy(cr->qual, scratch->data, (size_t)len);
                else {
                    if (n > 0) memcpy(cr->qual, scratch->data, (size_t)n);
                    memset(cr->qual + n, 255, (size_t)(len - n));
                }
            }
        }
    }
    if (cf & 0x8) cr->len = 0;
    cr->seq_len = cr->len;
    *nm_out = nm;
    return 0;
}

static int decode_slice_records(CompHdr *h, SliceHdr *sh, CContainer *cont,
                                CBlock *blocks, int nblocks, CBlock *core,
                                CBlock **ext, int n_ext,
                                RefDB *refdb, SamHdrInfo *hdr,
                                CRec *recs) {
    (void)blocks; (void)nblocks;
    Buf ab; buf_init(&ab);
    Buf nb; buf_init(&nb);
    Buf md; buf_init(&md);
    Buf scratch; buf_init(&scratch);
    int32_t last_apos = sh->ref_seq_start;
    int unknown_rg = -1;
    if (hdr->n_rg > 0 && hdr->rg_name[hdr->n_rg - 1] &&
        strcmp(hdr->rg_name[hdr->n_rg - 1], "UNKNOWN") == 0) {
        unknown_rg = hdr->n_rg - 1;
    }
    /* Reference for fixed-ref slice */
    const uint8_t *slice_ref = NULL;
    int64_t slice_ref_len = 0;
    int64_t slice_ref_start = sh->ref_seq_start;
    int64_t slice_ref_end = (int64_t)sh->ref_seq_start + sh->ref_seq_span - 1;
    int slice_has_ref = 0;
    if (sh->ref_seq_id >= 0) {
        if (sh->ref_base_id >= 0) {
            CBlock *rb = find_ext_block(ext, n_ext, sh->ref_base_id);
            if (!rb) { fprintf(stderr, "cram_decode: embedded ref block %d not found\n", sh->ref_base_id); return -1; }
            slice_ref = rb->data;
            slice_ref_len = (int64_t)rb->data_len;
            slice_has_ref = 1;
        } else if (!h->no_ref) {
            if (sh->ref_seq_id >= hdr->n_sq) { fprintf(stderr, "cram_decode: bad ref id %d\n", sh->ref_seq_id); return -1; }
            int ridx = refdb_find(refdb, hdr->sq_name[sh->ref_seq_id]);
            if (ridx < 0) {
                fprintf(stderr, "cram_decode: reference %s not found in FASTA\n", hdr->sq_name[sh->ref_seq_id]);
                return -1;
            }
            if (refdb_load(refdb, ridx) < 0) return -1;
            slice_ref = refdb->contigs[ridx].seq;
            slice_ref_len = (int64_t)refdb->contigs[ridx].seq_len;
            slice_has_ref = 1;
            if (slice_ref_end > slice_ref_len) slice_ref_end = slice_ref_len;
            int all_zero = 1;
            for (int i = 0; i < 16; i++) if (sh->md5[i]) { all_zero = 0; break; }
            if (!all_zero && sh->ref_seq_start >= 1 && sh->ref_seq_span >= 0) {
                int64_t off = (int64_t)sh->ref_seq_start - 1;
                int64_t n = sh->ref_seq_span;
                if (off < 0) off = 0;
                if (off + n > slice_ref_len) n = slice_ref_len - off;
                if (n < 0) n = 0;
                MD5Ctx mc; md5_init(&mc);
                md5_update(&mc, slice_ref + off, (size_t)n);
                uint8_t digest[16]; md5_final(&mc, digest);
                if (memcmp(digest, sh->md5, 16) != 0) {
                    char a[33], b[33]; md5_hex(sh->md5, a); md5_hex(digest, b);
                    fprintf(stderr, "cram_decode: reference MD5 mismatch at %s:%d-%lld (cram %s ref %s)\n",
                            hdr->sq_name[sh->ref_seq_id], sh->ref_seq_start,
                            (long long)(sh->ref_seq_start + sh->ref_seq_span - 1), a, b);
                    return -1;
                }
            }
        }
    }
    int cur_ref_id = -99;
    const uint8_t *cur_ref = slice_ref;
    int64_t cur_ref_len = slice_ref_len;
    int64_t cur_ref_start = slice_ref_start;
    int64_t cur_ref_end = slice_ref_end;
    int cur_has_ref = slice_has_ref;

    for (int rec = 0; rec < sh->num_records; rec++) {
        CRec *cr = &recs[rec];
        memset(cr, 0, sizeof(*cr));
        cr->mate_line = -1;
        cr->explicit_tlen = INT64_MIN;
        cr->tlen = INT64_MIN;
        int32_t bf = 0x4;
        int32_t cf = 0;
        if (h->codecs[DS_BF]) {
            if (decode_int(h->codecs[DS_BF], core, ext, n_ext, &bf) < 0) return -1;
        }
        cr->flags = bf;
        if (h->codecs[DS_CF]) {
            if (decode_int(h->codecs[DS_CF], core, ext, n_ext, &cf) < 0) return -1;
        }
        cr->cram_flags = cf;
        if (sh->ref_seq_id == -2) {
            if (h->codecs[DS_RI]) {
                if (decode_int(h->codecs[DS_RI], core, ext, n_ext, &cr->ref_id) < 0) return -1;
            } else {
                cr->ref_id = -1;
            }
            if (cr->ref_id < -1 || cr->ref_id >= hdr->n_sq) return -1;
            if (cr->ref_id != cur_ref_id) {
                cur_ref_id = cr->ref_id;
                if (cr->ref_id >= 0 && !h->no_ref) {
                    int ridx = refdb_find(refdb, hdr->sq_name[cr->ref_id]);
                    if (ridx < 0) {
                        fprintf(stderr, "cram_decode: reference %s not found in FASTA\n", hdr->sq_name[cr->ref_id]);
                        return -1;
                    }
                    if (refdb_load(refdb, ridx) < 0) return -1;
                    cur_ref = refdb->contigs[ridx].seq;
                    cur_ref_len = (int64_t)refdb->contigs[ridx].seq_len;
                    cur_ref_start = 1;
                    cur_ref_end = cur_ref_len;
                    cur_has_ref = 1;
                } else {
                    cur_ref = NULL;
                    cur_ref_len = 0;
                    cur_ref_start = 0;
                    cur_ref_end = 0;
                    cur_has_ref = 0;
                }
            }
        } else {
            cr->ref_id = sh->ref_seq_id;
        }
        if (cr->ref_id < -1 || cr->ref_id >= hdr->n_sq) return -1;
        if (h->codecs[DS_RL]) {
            if (decode_int(h->codecs[DS_RL], core, ext, n_ext, &cr->len) < 0 || cr->len < 0) return -1;
        } else {
            cr->len = 0;
        }
        if (h->codecs[DS_AP]) {
            int32_t ap = 0;
            if (decode_int(h->codecs[DS_AP], core, ext, n_ext, &ap) < 0) return -1;
            if (h->ap_delta) ap += last_apos;
            cr->apos = ap;
            last_apos = ap;
        } else {
            cr->apos = cont->ref_seq_start;
        }
        if (h->codecs[DS_RG]) {
            if (decode_int(h->codecs[DS_RG], core, ext, n_ext, &cr->rg) < 0) return -1;
            if (cr->rg == unknown_rg) cr->rg = -1;
        } else {
            cr->rg = -1;
        }
        /* Read name */
        if (h->read_names_included) {
            if (h->codecs[DS_RN]) {
                int n = 0;
                const uint8_t *sp = NULL;
                int sr = decode_bytes_span(h->codecs[DS_RN], core, ext, n_ext, &n, &sp);
                if (sr < 0) return -1;
                if (sr == 0) {
                    cr->name = (char *)malloc((size_t)n + 1);
                    if (!cr->name) return -1;
                    if (n > 0) memcpy(cr->name, sp, (size_t)n);
                    cr->name[n] = 0;
                    cr->name_len = n;
                } else {
                    nb.len = 0;
                    if (decode_bytes(h->codecs[DS_RN], core, ext, n_ext, &nb, &n) < 0) return -1;
                    cr->name = (char *)malloc((size_t)n + 1);
                    if (!cr->name) return -1;
                    if (n > 0) memcpy(cr->name, nb.data, (size_t)n);
                    cr->name[n] = 0;
                    cr->name_len = n;
                }
            }
        }
        /* Mate fields */
        if ((h->codecs[DS_CF]) && (cf & 0x2)) {
            if (h->codecs[DS_MF]) {
                if (decode_int(h->codecs[DS_MF], core, ext, n_ext, &cr->mate_flags) < 0) return -1;
            } else {
                cr->mate_flags = 0;
            }
            if (!h->read_names_included && h->codecs[DS_RN]) {
                int n = 0;
                const uint8_t *sp = NULL;
                int sr = decode_bytes_span(h->codecs[DS_RN], core, ext, n_ext, &n, &sp);
                if (sr < 0) return -1;
                if (sr == 0) {
                    cr->name = (char *)malloc((size_t)n + 1);
                    if (!cr->name) return -1;
                    if (n > 0) memcpy(cr->name, sp, (size_t)n);
                    cr->name[n] = 0;
                    cr->name_len = n;
                } else {
                    nb.len = 0;
                    if (decode_bytes(h->codecs[DS_RN], core, ext, n_ext, &nb, &n) < 0) return -1;
                    cr->name = (char *)malloc((size_t)n + 1);
                    if (!cr->name) return -1;
                    if (n > 0) memcpy(cr->name, nb.data, (size_t)n);
                    cr->name[n] = 0;
                    cr->name_len = n;
                }
            }
            if (h->codecs[DS_NS]) {
                if (decode_int(h->codecs[DS_NS], core, ext, n_ext, &cr->mate_ref_id) < 0) return -1;
                if (cr->mate_ref_id < -1 || cr->mate_ref_id >= hdr->n_sq) return -1;
            }
            if (h->codecs[DS_NP]) {
                if (decode_int(h->codecs[DS_NP], core, ext, n_ext, &cr->mate_pos) < 0) return -1;
            }
            if (h->codecs[DS_TS]) {
                int32_t ts = 0;
                if (decode_int(h->codecs[DS_TS], core, ext, n_ext, &ts) < 0) return -1;
                cr->tlen = ts;
            }
        } else if ((h->codecs[DS_CF]) && (cf & 0x4)) {
            if (h->codecs[DS_NF]) {
                if (decode_int(h->codecs[DS_NF], core, ext, n_ext, &cr->mate_line) < 0) return -1;
                cr->mate_line += rec + 1;
                cr->mate_ref_id = -1;
                cr->tlen = INT64_MIN;
                cr->mate_pos = 0;
            } else {
                cr->mate_flags = 0;
                cr->tlen = INT64_MIN;
            }
            if (cf & 0x10) {
                if (h->codecs[DS_TS]) {
                    int32_t ts = 0;
                    if (decode_int(h->codecs[DS_TS], core, ext, n_ext, &ts) < 0) return -1;
                    cr->explicit_tlen = ts;
                }
            }
        } else if ((h->codecs[DS_CF]) && (cf & 0x10)) {
            if (h->codecs[DS_TS]) {
                int32_t ts = 0;
                if (decode_int(h->codecs[DS_TS], core, ext, n_ext, &ts) < 0) return -1;
                cr->explicit_tlen = ts;
            }
        } else {
            cr->mate_flags = 0;
            cr->tlen = INT64_MIN;
        }
        /* Aux tags */
        int has_MD = 0, has_NM = 0, cf_tag_val = -1;
        if (h->codecs[DS_TL] && h->ntd > 0) {
            int32_t tl = 0;
            if (decode_int(h->codecs[DS_TL], core, ext, n_ext, &tl) < 0) return -1;
            if (tl < 0 || tl >= h->ntd) return -1;
            const char *tn = h->td[tl];
            int ntags = (int)strlen(tn) / 3;
            ab.len = 0;
            for (int ti = 0; ti < ntags; ti++) {
                const char *tag = tn + ti * 3;
                if (tag[0] == 'M' && tag[1] == 'D') has_MD = (tag[2] == '*') ? 0 : 1;
                if (tag[0] == 'N' && tag[1] == 'M') has_NM = (tag[2] == '*') ? 0 : 1;
                uint32_t key = ((uint32_t)(uint8_t)tag[0] << 16) |
                               ((uint32_t)(uint8_t)tag[1] << 8) |
                               (uint32_t)(uint8_t)tag[2];
                Codec *tc = find_tag_codec(h, key);
                if (!tc) { fprintf(stderr, "cram_decode: no tag codec for %c%c%c\n", tag[0], tag[1], tag[2]); return -1; }
                if (tag[0] == 'c' && tag[1] == 'F' && tag[2] == 'C') {
                    uint8_t cfv = 0;
                    int n = 1;
                    if (decode_bytes_into(tc, core, ext, n_ext, &cfv, &n) < 0 || n != 1) return -1;
                    cf_tag_val = cfv;
                    continue;
                }
                if (buf_put(&ab, tag, 3) < 0) return -1;
                int n = 1;
                if (decode_bytes_append(tc, core, ext, n_ext, &ab, &n) < 0) return -1;
            }
            if (cf_tag_val >= 0) {
                if (cf_tag_val & 1) has_MD = 1;
                if (cf_tag_val & 2) has_NM = 1;
            }
            if (ab.len > 0) {
                cr->aux = (uint8_t *)malloc(ab.len);
                if (!cr->aux) return -1;
                memcpy(cr->aux, ab.data, ab.len);
                cr->aux_len = (int)ab.len;
            }
        }
        /* Sequence/quality allocation */
        if (cr->len > 0) {
            cr->seq = (uint8_t *)malloc((size_t)cr->len);
            cr->qual = (uint8_t *)malloc((size_t)cr->len);
            if (!cr->seq || !cr->qual) return -1;
            if (!cur_has_ref) memset(cr->seq, '=', (size_t)cr->len);
            if (!((cf & 0x1) && h->codecs[DS_QS])) memset(cr->qual, 255, (size_t)cr->len);
        }
        if (!(cr->flags & 0x4)) {
            if (cr->apos <= 0) { fprintf(stderr, "cram_decode: mapped read with apos=%d\n", cr->apos); return -1; }
            int decode_md = 0, decode_nm = 0;
            if (!(cf & 0x8) && cur_has_ref && cr->ref_id >= 0) {
                decode_md = !has_MD;
                decode_nm = !has_NM;
            }
            md.len = 0;
            uint32_t nm = 0;
            if (decode_seq_record(h, core, ext, n_ext, cr, cur_ref, cur_ref_len,
                                  cur_ref_start, cur_ref_end, cur_has_ref,
                                  decode_md, decode_nm, &md, &nm, &scratch) < 0) {
                return -1;
            }
            if (decode_md || decode_nm) {
                size_t extra = 0;
                if (decode_md) extra += 3 + md.len + 1;
                if (decode_nm) extra += 3 + (nm <= 255 ? 1 : (nm <= 65535 ? 2 : 4));
                uint8_t *na = (uint8_t *)realloc(cr->aux, (size_t)cr->aux_len + extra);
                if (!na) return -1;
                cr->aux = na;
                uint8_t *p = na + cr->aux_len;
                if (decode_md) {
                    memcpy(p, "MDZ", 3); p += 3;
                    if (md.len) memcpy(p, md.data, md.len);
                    p += md.len;
                    *p++ = 0;
                }
                if (decode_nm) {
                    memcpy(p, "NM", 2); p += 2;
                    if (nm <= 255) {
                        *p++ = 'C'; *p++ = (uint8_t)nm;
                    } else if (nm <= 65535) {
                        *p++ = 'S'; *p++ = (uint8_t)(nm & 0xff); *p++ = (uint8_t)((nm >> 8) & 0xff);
                    } else {
                        *p++ = 'I';
                        *p++ = (uint8_t)(nm & 0xff); *p++ = (uint8_t)((nm >> 8) & 0xff);
                        *p++ = (uint8_t)((nm >> 16) & 0xff); *p++ = (uint8_t)((nm >> 24) & 0xff);
                    }
                }
                cr->aux_len += (int)extra;
            }
        } else {
            cr->aend = cr->apos;
            cr->mqual = 0;
            if (h->codecs[DS_BA] && cr->len > 0) {
                int n = cr->len;
                const uint8_t *sp = NULL;
                int sr = decode_bytes_span(h->codecs[DS_BA], core, ext, n_ext, &n, &sp);
                if (sr < 0) return -1;
                if (sr == 0) {
                    if (n > cr->len) n = cr->len;
                    memcpy(cr->seq, sp, (size_t)n);
                } else {
                    scratch.len = 0;
                    if (decode_bytes(h->codecs[DS_BA], core, ext, n_ext, &scratch, &n) < 0) return -1;
                    if (n > cr->len) n = cr->len;
                    memcpy(cr->seq, scratch.data, (size_t)n);
                }
            }
            if ((cf & 0x1) && h->codecs[DS_QS] && cr->len > 0) {
                int n = cr->len;
                const uint8_t *sp = NULL;
                int sr = decode_bytes_span(h->codecs[DS_QS], core, ext, n_ext, &n, &sp);
                if (sr < 0) return -1;
                if (sr == 0) {
                    int cp = n > cr->len ? cr->len : n;
                    if (cp > 0) memcpy(cr->qual, sp, (size_t)cp);
                    if (cp < cr->len) memset(cr->qual + cp, 255, (size_t)(cr->len - cp));
                } else {
                    scratch.len = 0;
                    if (decode_bytes(h->codecs[DS_QS], core, ext, n_ext, &scratch, &n) < 0) return -1;
                    int cp = n > cr->len ? cr->len : n;
                    if (cp > 0) memcpy(cr->qual, scratch.data, (size_t)cp);
                    if (cp < cr->len) memset(cr->qual + cp, 255, (size_t)(cr->len - cp));
                }
            } else if (cr->len > 0) {
                memset(cr->qual, 255, (size_t)cr->len);
            }
            if (cf & 0x8) cr->len = 0;
            cr->seq_len = cr->len;
        }
        if (cr->rg >= 0 && cr->rg < hdr->n_rg) {
            const char *rn = hdr->rg_name[cr->rg];
            size_t rl = strlen(rn);
            uint8_t *na = (uint8_t *)realloc(cr->aux, (size_t)cr->aux_len + 3 + rl + 1);
            if (!na) return -1;
            cr->aux = na;
            uint8_t *p = na + cr->aux_len;
            memcpy(p, "RGZ", 3); p += 3;
            memcpy(p, rn, rl); p += rl;
            *p++ = 0;
            cr->aux_len += (int)(3 + rl + 1);
        }
        if (!h->qs_seq_orient && h->codecs[DS_QS] && (cr->flags & 0x10) && cr->len > 0) {
            for (int i = 0, j = cr->len - 1; i < j; i++, j--) {
                uint8_t t = cr->qual[i]; cr->qual[i] = cr->qual[j]; cr->qual[j] = t;
            }
        }
    }
    /* Mate xref (simplified but matching htslib for detached/unpaired) */
    for (int rec = 0; rec < sh->num_records; rec++) {
        CRec *cr = &recs[rec];
        if (cr->mate_line >= 0) {
            if (cr->mate_line < sh->num_records) {
                CRec *m = &recs[cr->mate_line];
                cr->mate_pos = m->apos;
                cr->mate_ref_id = m->ref_id;
                cr->flags |= 0x1;
                if (m->flags & 0x4) { cr->flags |= 0x8; cr->tlen = 0; }
                if (cr->flags & 0x4) cr->tlen = 0;
                if (m->flags & 0x10) cr->flags |= 0x20;
                if (cr->tlen == INT64_MIN) cr->tlen = 0;
            }
        } else {
            if (cr->mate_flags & 1) cr->flags |= 0x1 | 0x20;
            if (cr->mate_flags & 2) cr->flags |= 0x8;
            if (cr->tlen == INT64_MIN) cr->tlen = 0;
        }
        if (cr->explicit_tlen != INT64_MIN) cr->tlen = cr->explicit_tlen;
    }
    buf_free(&ab);
    buf_free(&nb);
    buf_free(&md);
    buf_free(&scratch);
    return 0;
}

/* Float formatting matching htslib kputd for B:f arrays */
static void kputd_buf(double d, Buf *out) {
    char tmp[64];
    if (d == 0) {
        if (signbit(d)) buf_put(out, "-0", 2);
        else buf_putc(out, '0');
        return;
    }
    int neg = 0;
    if (d < 0) { neg = 1; d = -d; }
    if (!(d >= 0.0001 && d <= 999999)) {
        int n = snprintf(tmp, sizeof(tmp), "%g", d);
        if (neg) buf_putc(out, '-');
        buf_put(out, tmp, (size_t)n);
        return;
    }
    char buf[21];
    char *cp = buf + 20, *ep;
    uint32_t i;
    if (d < 0.001)         i = (uint32_t)rint(d * 1000000000.0), cp -= 1;
    else if (d < 0.01)     i = (uint32_t)rint(d * 100000000.0), cp -= 2;
    else if (d < 0.1)      i = (uint32_t)rint(d * 10000000.0), cp -= 3;
    else if (d < 1)        i = (uint32_t)rint(d * 1000000.0), cp -= 4;
    else if (d < 10)       i = (uint32_t)rint(d * 100000.0), cp -= 5;
    else if (d < 100)      i = (uint32_t)rint(d * 10000.0), cp -= 6;
    else if (d < 1000)     i = (uint32_t)rint(d * 1000.0), cp -= 7;
    else if (d < 10000)    i = (uint32_t)rint(d * 100.0), cp -= 8;
    else if (d < 100000)   i = (uint32_t)rint(d * 10.0), cp -= 9;
    else                   i = (uint32_t)rint(d), cp -= 10;
    static const char dig2[] =
        "00010203040506070809"
        "10111213141516171819"
        "20212223242526272829"
        "30313233343536373839"
        "40414243444546474849"
        "50515253545556575859"
        "60616263646566676869"
        "70717273747576777879"
        "80818283848586878889"
        "90919293949596979899";
    memcpy(cp -= 2, &dig2[2 * (i % 100)], 2); i /= 100;
    memcpy(cp -= 2, &dig2[2 * (i % 100)], 2); i /= 100;
    memcpy(cp -= 2, &dig2[2 * (i % 100)], 2);
    if (i >= 100) *--cp = (char)('0' + (i / 100));
    int p = (int)(buf + 20 - cp);
    if (p <= 10) {
        ep = cp + 5;
        while (p < 10) { *--cp = '0'; p++; }
        *--cp = '.';
        *--cp = '0';
    } else {
        char *xp = --cp;
        ep = cp + 6;
        while (p > 10) { xp[0] = xp[1]; xp++; p--; }
        xp[0] = '.';
    }
    while (*ep == '0' && ep > cp) ep--;
    if (*ep && *ep != '.') ep++;
    *ep = 0;
    if (neg) buf_putc(out, '-');
    buf_put(out, cp, (size_t)(ep - cp));
}

static inline void buf_put_uint(Buf *b, uint64_t v) {
    if (buf_reserve(b, 24) < 0) return;
    char tmp[24];
    char *p = tmp + sizeof(tmp);
    do { *--p = (char)('0' + (v % 10)); v /= 10; } while (v);
    size_t n = (size_t)(tmp + sizeof(tmp) - p);
    memcpy(b->data + b->len, p, n);
    b->len += n;
}

static inline void buf_put_int(Buf *b, int64_t v) {
    if (v < 0) {
        buf_putc(b, '-');
        buf_put_uint(b, (uint64_t)(-(v + 1)) + 1);
    } else {
        buf_put_uint(b, (uint64_t)v);
    }
}

static void sam_put_aux(Buf *out, const uint8_t *aux, int aux_len) {
    const uint8_t *p = aux;
    const uint8_t *end = aux + aux_len;
    while (end - p >= 3) {
        uint8_t tag0 = p[0], tag1 = p[1], type = p[2];
        p += 3;
        if (buf_reserve(out, 4) < 0) return;
        uint8_t *q = out->data + out->len;
        q[0] = '\t'; q[1] = tag0; q[2] = tag1; q[3] = ':';
        out->len += 4;
        if (type == 'C') {
            if (p >= end) return;
            buf_put(out, "i:", 2);
            buf_put_uint(out, *p++);
        } else if (type == 'c') {
            if (p >= end) return;
            buf_put(out, "i:", 2);
            buf_put_int(out, (int8_t)*p++);
        } else if (type == 'S') {
            if (end - p < 2) return;
            uint16_t v = (uint16_t)(p[0] | (p[1] << 8)); p += 2;
            buf_put(out, "i:", 2);
            buf_put_uint(out, v);
        } else if (type == 's') {
            if (end - p < 2) return;
            int16_t v = (int16_t)(uint16_t)(p[0] | (p[1] << 8)); p += 2;
            buf_put(out, "i:", 2);
            buf_put_int(out, v);
        } else if (type == 'I') {
            if (end - p < 4) return;
            uint32_t v = rd_u32le(p); p += 4;
            buf_put(out, "i:", 2);
            buf_put_uint(out, v);
        } else if (type == 'i') {
            if (end - p < 4) return;
            int32_t v = (int32_t)rd_u32le(p); p += 4;
            buf_put(out, "i:", 2);
            buf_put_int(out, v);
        } else if (type == 'A') {
            if (p >= end) return;
            if (buf_reserve(out, 3) < 0) return;
            uint8_t *a = out->data + out->len;
            a[0] = 'A'; a[1] = ':'; a[2] = *p++;
            out->len += 3;
        } else if (type == 'f') {
            if (end - p < 4) return;
            uint32_t u = rd_u32le(p); p += 4;
            float fv; memcpy(&fv, &u, 4);
            char tmp[64]; int n = snprintf(tmp, sizeof(tmp), "f:%g", (double)fv);
            buf_put(out, tmp, (size_t)n);
        } else if (type == 'd') {
            if (end - p < 8) return;
            uint64_t u = rd_u64le(p); p += 8;
            double dv; memcpy(&dv, &u, 8);
            char tmp[64]; int n = snprintf(tmp, sizeof(tmp), "d:%g", dv);
            buf_put(out, tmp, (size_t)n);
        } else if (type == 'Z' || type == 'H') {
            if (buf_reserve(out, 2) < 0) return;
            uint8_t *z = out->data + out->len;
            z[0] = type; z[1] = ':';
            out->len += 2;
            const uint8_t *nul = (const uint8_t *)memchr(p, 0, (size_t)(end - p));
            size_t sl = nul ? (size_t)(nul - p) : (size_t)(end - p);
            if (sl > 0) buf_put(out, p, sl);
            p += sl;
            if (p < end) p++;
        } else if (type == 'B') {
            if (p >= end) return;
            uint8_t sub = *p++;
            int es = 0;
            if (sub == 'c' || sub == 'C' || sub == 'A') es = 1;
            else if (sub == 's' || sub == 'S') es = 2;
            else if (sub == 'i' || sub == 'I' || sub == 'f') es = 4;
            else return;
            if (end - p < 4) return;
            uint32_t count = rd_u32le(p); p += 4;
            if ((size_t)(end - p) / (size_t)es < count) return;
            buf_put(out, "B:", 2);
            buf_putc(out, sub);
            for (uint32_t i = 0; i < count; i++) {
                buf_putc(out, ',');
                if (sub == 'c') { buf_put_int(out, (int8_t)*p); p += 1; }
                else if (sub == 'C') { buf_put_uint(out, *p); p += 1; }
                else if (sub == 'A') { buf_putc(out, *p); p += 1; }
                else if (sub == 's') { int16_t v = (int16_t)(uint16_t)(p[0] | (p[1] << 8)); buf_put_int(out, v); p += 2; }
                else if (sub == 'S') { uint16_t v = (uint16_t)(p[0] | (p[1] << 8)); buf_put_uint(out, v); p += 2; }
                else if (sub == 'i') { int32_t v = (int32_t)rd_u32le(p); buf_put_int(out, v); p += 4; }
                else if (sub == 'I') { uint32_t v = rd_u32le(p); buf_put_uint(out, v); p += 4; }
                else if (sub == 'f') { uint32_t u = rd_u32le(p); float fv; memcpy(&fv, &u, 4); kputd_buf((double)fv, out); p += 4; }
            }
        } else {
            return;
        }
    }
}

static void sam_write_record(FILE *out, SamHdrInfo *hdr, CRec *cr, int64_t record_counter, int rec_index, const char *prefix, Buf *line) {
    line->len = 0;
    char tmp[128];
    if (cr->name_len > 0 && cr->name) {
        buf_put(line, cr->name, (size_t)cr->name_len);
    } else if (cr->name != NULL) {
        /* read_names_included with an empty read name: preserve it */
    } else {
        const char *pfx = prefix ? prefix : "cram";
        int n = snprintf(tmp, sizeof(tmp), "%s:%lld", pfx,
                         (long long)(record_counter + (cr->mate_line >= 0 && cr->mate_line < rec_index ? cr->mate_line + 1 : rec_index + 1)));
        buf_put(line, tmp, (size_t)n);
    }
    buf_putc(line, '\t');
    buf_put_int(line, cr->flags);
    buf_putc(line, '\t');
    if (cr->ref_id >= 0 && cr->ref_id < hdr->n_sq) buf_put(line, hdr->sq_name[cr->ref_id], strlen(hdr->sq_name[cr->ref_id]));
    else buf_putc(line, '*');
    buf_putc(line, '\t');
    buf_put_int(line, cr->apos);
    buf_putc(line, '\t');
    buf_put_int(line, cr->mqual);
    buf_putc(line, '\t');
    if (cr->ncigar > 0) {
        static const char opch[] = "MIDNSHP=X";
        if (buf_reserve(line, (size_t)cr->ncigar * 12 + 1) < 0) return;
        uint8_t *dst = line->data + line->len;
        for (int i = 0; i < cr->ncigar; i++) {
            uint32_t op = cr->cigar[i] & 0xf;
            uint32_t len = cr->cigar[i] >> 4;
            char digits[12];
            int k = 0;
            do { digits[k++] = (char)('0' + (len % 10)); len /= 10; } while (len);
            while (k) *dst++ = (uint8_t)digits[--k];
            *dst++ = (uint8_t)(op < 9 ? opch[op] : '?');
        }
        line->len = (size_t)(dst - line->data);
    } else {
        buf_putc(line, '*');
    }
    buf_putc(line, '\t');
    if (cr->mate_ref_id < 0) buf_putc(line, '*');
    else if (cr->mate_ref_id == cr->ref_id) buf_putc(line, '=');
    else if (cr->mate_ref_id < hdr->n_sq) buf_put(line, hdr->sq_name[cr->mate_ref_id], strlen(hdr->sq_name[cr->mate_ref_id]));
    else buf_putc(line, '*');
    buf_putc(line, '\t');
    buf_put_int(line, cr->mate_pos);
    buf_putc(line, '\t');
    buf_put_int(line, cr->tlen);
    buf_putc(line, '\t');
    if (cr->seq_len > 0 && cr->seq) {
        buf_put(line, cr->seq, (size_t)cr->seq_len);
        buf_putc(line, '\t');
        if (cr->qual && cr->qual[0] != 0xff) {
            if (buf_reserve(line, (size_t)cr->seq_len + 1) < 0) return;
            uint8_t *dst = line->data + line->len;
            const uint8_t *q = cr->qual;
            for (int i = 0; i < cr->seq_len; i++) dst[i] = (uint8_t)(q[i] + 33);
            line->len += (size_t)cr->seq_len;
        } else {
            buf_putc(line, '*');
        }
    } else {
        buf_put(line, "*\t*", 3);
    }
    if (cr->aux && cr->aux_len > 0) sam_put_aux(line, cr->aux, cr->aux_len);
    buf_putc(line, '\n');
    fwrite(line->data, 1, line->len, out);
    g_last_out_bytes += (int64_t)line->len;
}

static int cram_decode_buf(const uint8_t *filebuf, size_t flen, const char *ref_path, const char *out_path,
                           int out_bam, int include_header) {
    int64_t t0 = now_ms();
    g_last_records = g_last_bases = g_last_bytes = g_last_containers = g_last_blocks = 0;
    g_last_out_bytes = 0;
    Buf line; buf_init(&line);
    if (out_bam) {
        fprintf(stderr, "cram_decode: BAM output not implemented; use SAM\n");
        return -1;
    }
    if (flen < 26) return -1;
    if (memcmp(filebuf, "CRAM", 4) != 0) { fprintf(stderr, "cram_decode: not a CRAM file\n"); return -1; }
    if (filebuf[4] != 3) { fprintf(stderr, "cram_decode: unsupported CRAM version %d.%d\n", filebuf[4], filebuf[5]); return -1; }
    char prefix[21];
    memcpy(prefix, filebuf + 6, 20);
    prefix[20] = 0;

    RefDB refdb;
    memset(&refdb, 0, sizeof(refdb));
    int have_refdb = 0;
    if (ref_path && ref_path[0]) {
        if (refdb_open(&refdb, ref_path) < 0) {
            fprintf(stderr, "cram_decode: cannot open reference %s\n", ref_path);
            return -1;
        }
        have_refdb = 1;
    }

    FILE *out = stdout;
    if (out_path && strcmp(out_path, "-") != 0) {
        out = fopen(out_path, "wb");
        if (!out) { fprintf(stderr, "cram_decode: cannot create %s: %s\n", out_path, strerror(errno)); if (have_refdb) refdb_free(&refdb); return -1; }
    }

    size_t pos = 26;
    CContainer cont;
    if (cram_read_container_header(filebuf, flen, &pos, &cont) < 0) {
        fprintf(stderr, "cram_decode: cannot read header container\n");
        goto fail;
    }
    if (cont.num_blocks < 1) { fprintf(stderr, "cram_decode: header container has no blocks\n"); goto fail; }
    CBlock hb;
    if (cram_read_block(filebuf, flen, &pos, &hb) < 0) { fprintf(stderr, "cram_decode: cannot read header block\n"); goto fail; }
    if (hb.content_type != 0) { fprintf(stderr, "cram_decode: first block is not file header\n"); cblock_free(&hb); goto fail; }
    if (hb.data_len < 4) { cblock_free(&hb); goto fail; }
    uint32_t hlen = rd_u32le(hb.data);
    if ((size_t)hlen + 4 > hb.data_len) { cblock_free(&hb); goto fail; }
    char *header_text = (char *)malloc((size_t)hlen + 1);
    if (!header_text) { cblock_free(&hb); goto fail; }
    memcpy(header_text, hb.data + 4, hlen);
    header_text[hlen] = 0;
    cblock_free(&hb);
    pos = cont.header_end + (size_t)cont.length;
    ccontainer_free(&cont);

    SamHdrInfo hdr;
    if (samhdr_parse(header_text, hlen, &hdr) < 0) { free(header_text); goto fail; }
    if (include_header) {
        fwrite(header_text, 1, hlen, out);
        g_last_out_bytes += (int64_t)hlen;
        if (hlen > 0 && header_text[hlen - 1] != '\n') { fputc('\n', out); g_last_out_bytes += 1; }
    }
    free(header_text);

    int64_t total_records = 0, total_bases = 0, total_containers = 0, total_blocks = 0;
    while (pos < flen) {
        if (cram_read_container_header(filebuf, flen, &pos, &cont) < 0) {
            fprintf(stderr, "cram_decode: container header read failed at %zu\n", pos);
            samhdr_free(&hdr);
            goto fail;
        }
        if (cont.ref_seq_id == -1 && cont.ref_seq_start == 0x454f46 && cont.num_records == 0) {
            ccontainer_free(&cont);
            break;
        }
        if (cont.length == 0) {
            pos = cont.header_end;
            ccontainer_free(&cont);
            continue;
        }
        size_t container_end = cont.header_end + (size_t)cont.length;
        if (cont.num_blocks < 1) { ccontainer_free(&cont); samhdr_free(&hdr); goto fail; }
        CBlock chb;
        if (cram_read_block(filebuf, flen, &pos, &chb) < 0) { ccontainer_free(&cont); samhdr_free(&hdr); goto fail; }
        if (chb.content_type != 1) { fprintf(stderr, "cram_decode: expected compression header block\n"); cblock_free(&chb); ccontainer_free(&cont); samhdr_free(&hdr); goto fail; }
        CompHdr ch;
        if (parse_compression_header(chb.data, chb.data_len, &ch) < 0) {
            fprintf(stderr, "cram_decode: compression header parse failed\n");
            cblock_free(&chb); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
        }
        cblock_free(&chb);
        int blocks_read = 1;
        while (blocks_read < cont.num_blocks) {
            CBlock shb;
            if (cram_read_block(filebuf, flen, &pos, &shb) < 0) { comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail; }
            if (shb.content_type != 2 && shb.content_type != 3) {
                fprintf(stderr, "cram_decode: expected slice header block, got type %d\n", shb.content_type);
                cblock_free(&shb); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
            }
            SliceHdr sh;
            if (parse_slice_header(&shb, &sh) < 0) {
                fprintf(stderr, "cram_decode: slice header parse failed\n");
                cblock_free(&shb); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
            }
            cblock_free(&shb);
            blocks_read++;
            if (sh.num_blocks < 1 || blocks_read + sh.num_blocks > cont.num_blocks) {
                fprintf(stderr, "cram_decode: bad slice block count %d (container %d, read %d)\n",
                        sh.num_blocks, cont.num_blocks, blocks_read);
                slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
            }
            CBlock *sblocks = (CBlock *)calloc((size_t)sh.num_blocks, sizeof(CBlock));
            if (!sblocks) { slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail; }
            int ok = 1;
            for (int i = 0; i < sh.num_blocks; i++) {
                if (cram_read_block(filebuf, flen, &pos, &sblocks[i]) < 0) { ok = 0; break; }
            }
            if (!ok) {
                for (int i = 0; i < sh.num_blocks; i++) cblock_free(&sblocks[i]);
                free(sblocks); slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
            }
            blocks_read += sh.num_blocks;
            CBlock *core = NULL;
            CBlock **ext = (CBlock **)malloc((size_t)sh.num_blocks * sizeof(CBlock *));
            int n_ext = 0;
            if (!ext) { for (int i = 0; i < sh.num_blocks; i++) cblock_free(&sblocks[i]); free(sblocks); slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail; }
            for (int i = 0; i < sh.num_blocks; i++) {
                if (sblocks[i].content_type == 5) core = &sblocks[i];
                else if (sblocks[i].content_type == 4) ext[n_ext++] = &sblocks[i];
            }
            resolve_comp_blocks(&ch, ext, n_ext);
            if (!core) {
                fprintf(stderr, "cram_decode: slice has no CORE block\n");
                free(ext); for (int i = 0; i < sh.num_blocks; i++) cblock_free(&sblocks[i]); free(sblocks); slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
            }
            if (sh.ref_seq_id >= 0 && !have_refdb && sh.ref_base_id < 0 && !ch.no_ref) {
                fprintf(stderr, "cram_decode: reference required but none provided\n");
                free(ext); for (int i = 0; i < sh.num_blocks; i++) cblock_free(&sblocks[i]); free(sblocks); slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
            }
            CRec *recs = (CRec *)calloc((size_t)(sh.num_records > 0 ? sh.num_records : 1), sizeof(CRec));
            if (!recs) { free(ext); for (int i = 0; i < sh.num_blocks; i++) cblock_free(&sblocks[i]); free(sblocks); slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail; }
            if (decode_slice_records(&ch, &sh, &cont, sblocks, sh.num_blocks, core, ext, n_ext,
                                     &refdb, &hdr, recs) < 0) {
                fprintf(stderr, "cram_decode: slice decode failed (container %lld slice ref=%d start=%d nrec=%d)\n",
                        (long long)total_containers, sh.ref_seq_id, sh.ref_seq_start, sh.num_records);
                for (int i = 0; i < sh.num_records; i++) crec_free(&recs[i]);
                free(recs); free(ext); for (int i = 0; i < sh.num_blocks; i++) cblock_free(&sblocks[i]); free(sblocks); slicehdr_free(&sh); comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
            }
            for (int i = 0; i < sh.num_records; i++) {
                sam_write_record(out, &hdr, &recs[i], sh.record_counter, i, prefix, &line);
                total_records++;
                total_bases += recs[i].seq_len;
                crec_free(&recs[i]);
            }
            free(recs);
            free(ext);
            for (int i = 0; i < sh.num_blocks; i++) cblock_free(&sblocks[i]);
            free(sblocks);
            slicehdr_free(&sh);
        }
        if (pos != container_end) {
            fprintf(stderr, "cram_decode: container end mismatch pos=%zu want=%zu\n", pos, container_end);
            comphdr_free(&ch); ccontainer_free(&cont); samhdr_free(&hdr); goto fail;
        }
        comphdr_free(&ch);
        ccontainer_free(&cont);
        total_containers++;
        total_blocks += blocks_read;
    }
    samhdr_free(&hdr);
    if (out != stdout) fclose(out);
    if (have_refdb) refdb_free(&refdb);
    g_last_records = total_records;
    g_last_bases = total_bases;
    g_last_bytes = (int64_t)flen;
    g_last_containers = total_containers;
    g_last_blocks = total_blocks;
    g_last_ms = now_ms() - t0;
    buf_free(&line);
    return 0;

fail:
    buf_free(&line);
    if (out && out != stdout) fclose(out);
    if (have_refdb) refdb_free(&refdb);
    return -1;
}

int cram_decode_file_ex(const char *cram_path, const char *ref_path, const char *out_path,
                        int out_bam, int include_header) {
    FILE *in = fopen(cram_path, "rb");
    if (!in) { fprintf(stderr, "cram_decode: cannot open %s: %s\n", cram_path, strerror(errno)); return -1; }
    if (fseeko(in, 0, SEEK_END) != 0) { fclose(in); return -1; }
    off_t fsz = ftello(in);
    if (fsz < 26) { fclose(in); return -1; }
    rewind(in);
    uint8_t *filebuf = (uint8_t *)malloc((size_t)fsz + 4);
    if (!filebuf) { fclose(in); return -1; }
    if (fread(filebuf, 1, (size_t)fsz, in) != (size_t)fsz) { free(filebuf); fclose(in); return -1; }
    fclose(in);
    memset(filebuf + fsz, 0, 4);
    int rc = cram_decode_buf(filebuf, (size_t)fsz, ref_path, out_path, out_bam, include_header);
    free(filebuf);
    return rc;
}

int cram_decode_file(const char *cram_path, const char *ref_path, const char *out_path, int out_bam) {
    return cram_decode_file_ex(cram_path, ref_path, out_path, out_bam, 1);
}

int cram_decode_mem_to_path(const uint8_t *data, size_t len, const char *ref_path, const char *out_path, int include_header) {
    uint8_t *copy = (uint8_t *)malloc(len + 4);
    if (!copy) return -1;
    if (len) memcpy(copy, data, len);
    memset(copy + len, 0, 4);
    int rc = cram_decode_buf(copy, len, ref_path, out_path, 0, include_header);
    free(copy);
    return rc;
}

int cram_decode_file_to_path(const char *cram_path, const char *ref_path, const char *out_path, int include_header) {
    return cram_decode_file_ex(cram_path, ref_path, out_path, 0, include_header);
}

int cram_selftest(const char *bam_path, const char *ref_path, const char *tmp_cram, const char *tmp_sam) {
    if (cram_encode_file(bam_path, ref_path, tmp_cram, 6, 0, 0, 0) < 0) return -1;
    if (cram_decode_file(tmp_cram, ref_path, tmp_sam, 0) < 0) return -1;
    return 0;
}

/* ================================================================== */
/* ONTC cross-member CRAM recipe (CRR1): extract + rebuild            */
/* ================================================================== */
#include <libdeflate.h>
#include "rANS_static4x16.h"

typedef struct { uint8_t *p; size_t len; } CRBlob;

static int cr_put_u32(FILE *f, uint32_t v) {
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    return fwrite(b, 1, 4, f) == 4 ? 0 : -1;
}

static int cr_put_blob(FILE *f, const uint8_t *p, size_t n) {
    if (n > 0xffffffffu) return -1;
    if (cr_put_u32(f, (uint32_t)n) < 0) return -1;
    if (n && fwrite(p, 1, n, f) != n) return -1;
    return 0;
}

static int cr_put_byte(FILE *f, uint8_t v) {
    return fwrite(&v, 1, 1, f) == 1 ? 0 : -1;
}

static int cr_parse_container_hdr(const uint8_t *buf, size_t len, size_t pos,
                                  size_t *data_start, size_t *data_end,
                                  int32_t *nrec_out, int32_t *nblocks_out) {
    if (pos + 4 > len) return -1;
    int32_t clen = (int32_t)rd_u32le(buf + pos);
    if (clen < 0) return -1;
    const uint8_t *p = buf + pos + 4;
    const uint8_t *end = buf + len;
    int32_t ref_id, ref_start, ref_span, nrec, nblocks, nlandmarks;
    int64_t rec_ctr, nbases;
    if (itf8_get(&p, end, &ref_id) < 0) return -1;
    if (itf8_get(&p, end, &ref_start) < 0) return -1;
    if (itf8_get(&p, end, &ref_span) < 0) return -1;
    if (itf8_get(&p, end, &nrec) < 0) return -1;
    if (ltf8_get(&p, end, &rec_ctr) < 0) return -1;
    if (ltf8_get(&p, end, &nbases) < 0) return -1;
    if (itf8_get(&p, end, &nblocks) < 0) return -1;
    if (itf8_get(&p, end, &nlandmarks) < 0) return -1;
    if (nlandmarks < 0 || nblocks < 0 || nrec < 0) return -1;
    for (int32_t i = 0; i < nlandmarks; i++) {
        int32_t lm;
        if (itf8_get(&p, end, &lm) < 0) return -1;
    }
    if (p + 4 > end) return -1;
    p += 4;
    size_t ds = (size_t)(p - buf);
    size_t de = ds + (size_t)clen;
    if (de > len) return -1;
    *data_start = ds;
    *data_end = de;
    *nrec_out = nrec;
    *nblocks_out = nblocks;
    return 0;
}

/* Extract a CRR1 recipe from a CRAM v3 file.  The recipe file starts with a
 * 4-byte LE BAM member index used by ONTC recipe-cram members. */
int cram_recipe_extract_file(const char *cram_path, const char *recipe_path, uint32_t bam_member_index) {
    FILE *in = fopen(cram_path, "rb");
    if (!in) return -1;
    if (fseek(in, 0, SEEK_END) != 0) { fclose(in); return -1; }
    long fsz_l = ftell(in);
    if (fsz_l < 26 || fseek(in, 0, SEEK_SET) != 0) { fclose(in); return -1; }
    size_t fsz = (size_t)fsz_l;
    uint8_t *buf = (uint8_t *)malloc(fsz ? fsz : 1);
    if (!buf) { fclose(in); return -1; }
    if (fread(buf, 1, fsz, in) != fsz) { free(buf); fclose(in); return -1; }
    fclose(in);
    if (memcmp(buf, "CRAM", 4) != 0) { free(buf); return -1; }

    int rc = -1;
    FILE *out = NULL;
    struct libdeflate_compressor *c1 = NULL, *c6 = NULL;
    int32_t *ext_cid = NULL;
    uint8_t *ext_method = NULL;
    const uint8_t **ext_payload = NULL;
    size_t *ext_cs = NULL;
    uint8_t *raw = NULL;
    uint8_t *tmp = NULL;
    size_t raw_cap = 0, tmp_cap = 0;

    out = fopen(recipe_path, "wb");
    if (!out) goto done;
    if (cr_put_u32(out, bam_member_index) < 0) goto done;
    if (fwrite("CRR1", 1, 4, out) != 4) goto done;
    if (cr_put_blob(out, buf, 26) < 0) goto done;

    size_t pos = 26;
    size_t ds = 0, de = 0;
    int32_t nrec = 0, nblocks = 0;
    if (pos + 5 <= fsz && (int32_t)rd_u32le(buf + pos) == 15 && buf[pos + 4] == 0xff) goto done;
    if (cr_parse_container_hdr(buf, fsz, pos, &ds, &de, &nrec, &nblocks) < 0) goto done;
    if (cr_put_blob(out, buf + pos, de - pos) < 0) goto done;
    pos = de;

    long ncont_pos = ftell(out);
    if (ncont_pos < 0 || cr_put_u32(out, 0) < 0) goto done;
    uint32_t ncont = 0;

    c1 = libdeflate_alloc_compressor(1);
    c6 = libdeflate_alloc_compressor(6);
    if (!c1 || !c6) goto done;

    for (;;) {
        if (pos + 4 > fsz) goto done;
        int32_t clen = (int32_t)rd_u32le(buf + pos);
        if (pos + 5 <= fsz && clen == 15 && buf[pos + 4] == 0xff) {
            if (pos + 38 > fsz) goto done;
            if (cr_put_blob(out, buf + pos, 38) < 0) goto done;
            pos += 38;
            break;
        }
        size_t cstart = pos;
        if (cr_parse_container_hdr(buf, fsz, cstart, &ds, &de, &nrec, &nblocks) < 0) goto done;
        size_t ext_cap = nblocks > 0 ? (size_t)nblocks : 1;
        ext_cid = (int32_t *)malloc(sizeof(int32_t) * ext_cap);
        ext_method = (uint8_t *)malloc(ext_cap);
        ext_payload = (const uint8_t **)malloc(sizeof(uint8_t *) * ext_cap);
        ext_cs = (size_t *)malloc(sizeof(size_t) * ext_cap);
        if (!ext_cid || !ext_method || !ext_payload || !ext_cs) goto done;

        size_t comp_off = 0, comp_len = 0, slice_off = 0, slice_len = 0, core_off = 0, core_len = 0;
        int have_comp = 0, have_slice = 0, have_core = 0;
        size_t n_ext = 0;
        size_t q = ds;
        for (int32_t bi = 0; bi < nblocks; bi++) {
            size_t hstart = q;
            if (q + 2 > de) goto done;
            uint8_t method = buf[q], ctype = buf[q + 1];
            q += 2;
            const uint8_t *hp = buf + q;
            const uint8_t *hend = buf + de;
            int32_t cid, cs, us;
            if (itf8_get(&hp, hend, &cid) < 0) goto done;
            if (itf8_get(&hp, hend, &cs) < 0) goto done;
            if (itf8_get(&hp, hend, &us) < 0) goto done;
            if (cs < 0 || us < 0) goto done;
            size_t payload_off = (size_t)(hp - buf);
            if (payload_off + (size_t)cs + 4 > de) goto done;
            size_t blen = payload_off + (size_t)cs + 4 - hstart;
            if (ctype == 1) {
                if (have_comp) goto done;
                comp_off = hstart; comp_len = blen; have_comp = 1;
            } else if (ctype == 2) {
                if (have_slice) goto done;
                slice_off = hstart; slice_len = blen; have_slice = 1;
            } else if (ctype == 5) {
                if (have_core) goto done;
                core_off = hstart; core_len = blen; have_core = 1;
            } else if (ctype == 4) {
                if (n_ext >= ext_cap) goto done;
                ext_cid[n_ext] = cid;
                ext_method[n_ext] = method;
                ext_payload[n_ext] = buf + payload_off;
                ext_cs[n_ext] = (size_t)cs;
                n_ext++;
            } else {
                goto done;
            }
            q = payload_off + (size_t)cs + 4;
        }
        if (q != de || !have_comp || !have_slice || !have_core) goto done;
        if (cr_put_u32(out, (uint32_t)nrec) < 0) goto done;
        if (cr_put_blob(out, buf + cstart, ds - cstart) < 0) goto done;
        if (cr_put_blob(out, buf + comp_off, comp_len) < 0) goto done;
        if (cr_put_blob(out, buf + slice_off, slice_len) < 0) goto done;
        if (cr_put_blob(out, buf + core_off, core_len) < 0) goto done;
        if (cr_put_u32(out, (uint32_t)n_ext) < 0) goto done;
        for (size_t i = 0; i < n_ext; i++) {
            if (cr_put_u32(out, (uint32_t)ext_cid[i]) < 0) goto done;
            uint8_t method = ext_method[i];
            const uint8_t *payload = ext_payload[i];
            size_t cs = ext_cs[i];
            if (method == 0) {
                if (cr_put_byte(out, 0) < 0) goto done;
            } else if (method == 1) {
                int64_t need = cram_gzip_decompress(payload, cs, NULL, 0);
                if (need < 0) need = -need;
                if (need < 0 || need > 0x7fffffffl) goto done;
                if ((size_t)need > raw_cap) {
                    uint8_t *nr = (uint8_t *)realloc(raw, (size_t)need ? (size_t)need : 1);
                    if (!nr) goto done;
                    raw = nr; raw_cap = (size_t)need;
                }
                if (cram_gzip_decompress(payload, cs, raw, raw_cap) != need) goto done;
                size_t need_tmp = libdeflate_gzip_compress_bound(c1, (size_t)need);
                if (need_tmp > tmp_cap) {
                    uint8_t *nt = (uint8_t *)realloc(tmp, need_tmp ? need_tmp : 1);
                    if (!nt) goto done;
                    tmp = nt; tmp_cap = need_tmp;
                }
                size_t got1 = libdeflate_gzip_compress(c1, raw, (size_t)need, tmp, tmp_cap);
                uint8_t kind = 0;
                if (got1 == cs && memcmp(tmp, payload, cs) == 0) {
                    kind = 1;
                } else {
                    size_t got6 = libdeflate_gzip_compress(c6, raw, (size_t)need, tmp, tmp_cap);
                    if (got6 == cs && memcmp(tmp, payload, cs) == 0) {
                        kind = 2;
                    } else {
                        goto done;
                    }
                }
                if (cr_put_byte(out, kind) < 0) goto done;
            } else if (method == 5) {
                if (cs < 1) goto done;
                if (cr_put_byte(out, 3) < 0) goto done;
                if (cr_put_byte(out, payload[0]) < 0) goto done;
            } else {
                goto done;
            }
        }
        free(ext_cid); ext_cid = NULL;
        free(ext_method); ext_method = NULL;
        free(ext_payload); ext_payload = NULL;
        free(ext_cs); ext_cs = NULL;
        ncont++;
        pos = de;
    }
    if (pos != fsz) goto done;
    if (fseek(out, ncont_pos, SEEK_SET) != 0) goto done;
    if (cr_put_u32(out, ncont) < 0) goto done;
    if (fseek(out, 0, SEEK_END) != 0) goto done;
    if (fclose(out) != 0) { out = NULL; goto done; }
    out = NULL;
    rc = 0;

done:
    if (out) fclose(out);
    free(ext_cid);
    free(ext_method);
    free(ext_payload);
    free(ext_cs);
    free(raw);
    free(tmp);
    if (c1) libdeflate_free_compressor(c1);
    if (c6) libdeflate_free_compressor(c6);
    free(buf);
    return rc;
}


typedef struct { uint8_t *p; size_t len; } RBlob;

static int rb_u32(FILE *f, uint32_t *v) {
    uint8_t b[4];
    if (fread(b, 1, 4, f) != 4) return -1;
    *v = (uint32_t)b[0] | ((uint32_t)b[1]<<8) | ((uint32_t)b[2]<<16) | ((uint32_t)b[3]<<24);
    return 0;
}
static int rb_blob(FILE *f, RBlob *b) {
    uint32_t n;
    if (rb_u32(f, &n)) return -1;
    b->len = n;
    b->p = (uint8_t *)malloc(n ? n : 1);
    if (!b->p) return -1;
    if (n && fread(b->p, 1, n, f) != n) return -1;
    return 0;
}
static void rb_free(RBlob *b) { free(b->p); b->p = NULL; b->len = 0; }

/* Parse a stored raw CRAM block (method,type,cid,cs,us + payload + crc). */
static int rb_parse_block(const uint8_t *p, size_t len, int *method, int *type, int *cid,
                          const uint8_t **payload, size_t *cs, size_t *us) {
    if (len < 2) return -1;
    const uint8_t *end = p + len;
    *method = p[0]; *type = p[1]; p += 2;
    int32_t v;
    if (itf8_get(&p, end, &v) < 0) return -1; *cid = v;
    if (itf8_get(&p, end, &v) < 0) return -1; *cs = (size_t)v;
    if (itf8_get(&p, end, &v) < 0) return -1; *us = (size_t)v;
    if (p + *cs + 4 > end) return -1;
    *payload = p;
    return 0;
}

static int ch_ds_cid(CompHdr *h, int ds, int *cid1, int *cid2) {
    *cid1 = *cid2 = -1;
    Codec *c = h->codecs[ds];
    if (!c) return -1;
    if (c->type == 1) { *cid1 = c->u.ext.content_id; return 0; }
    if (c->type == 5) { *cid1 = c->u.bas.content_id; return 0; }
    if (c->type == 4) {
        if (c->u.bal.len_codec && c->u.bal.len_codec->type == 1) *cid1 = c->u.bal.len_codec->u.ext.content_id;
        if (c->u.bal.val_codec && c->u.bal.val_codec->type == 1) *cid2 = c->u.bal.val_codec->u.ext.content_id;
        return 0;
    }
    return -1;
}

static int ch_tag_cid(CompHdr *h, uint32_t key, int *cid) {
    *cid = -1;
    for (int i = 0; i < h->n_tag_codecs; i++) {
        if (h->tag_codecs[i].key != key) continue;
        Codec *c = h->tag_codecs[i].codec;
        if (!c) return -1;
        if (c->type == 5) { *cid = c->u.bas.content_id; return 0; }
        if (c->type == 4) {
            if (c->u.bal.val_codec && c->u.bal.val_codec->type == 1) { *cid = c->u.bal.val_codec->u.ext.content_id; return 0; }
            if (c->u.bal.len_codec && c->u.bal.len_codec->type == 1) { *cid = c->u.bal.len_codec->u.ext.content_id; return 0; }
        }
        return 0;
    }
    return -1;
}

/* Find series payload for a content id. */
static int rb_find_payload(int cid, SliceData *sd, CompHdr *h, const uint8_t **out, size_t *outlen) {
    for (int ds = 0; ds < DS_MAX; ds++) {
        if (ds == DS_BB_LEN || ds == DS_BB_VAL) continue;
        int c1, c2;
        if (ch_ds_cid(h, ds, &c1, &c2) < 0) continue;
        if (ds == DS_BB) {
            if (cid == c1 && c1 >= 0) { *out = sd->bs[DS_BB_LEN].data; *outlen = sd->bs[DS_BB_LEN].len; return 0; }
            if (cid == c2 && c2 >= 0) { *out = sd->bs[DS_BB_VAL].data; *outlen = sd->bs[DS_BB_VAL].len; return 0; }
            continue;
        }
        if (cid == c1 && c1 >= 0) {
            if (ds_is_int(ds)) { *out = sd->is[ds].buf.data; *outlen = sd->is[ds].buf.len; }
            else { *out = sd->bs[ds].data; *outlen = sd->bs[ds].len; }
            return 0;
        }
    }
    for (int ti = 0; ti < sd->ntags; ti++) {
        TagBlock *tb = &sd->tags[ti];
        uint32_t key = ((uint32_t)tb->key[0] << 16) | ((uint32_t)tb->key[1] << 8) | (uint32_t)tb->key[2];
        int tcid = -1;
        if (ch_tag_cid(h, key, &tcid) < 0) continue;
        if (cid == tcid) { *out = tb->data.data; *outlen = tb->data.len; return 0; }
    }
    return -1;
}

static int rb_write_ext_block(FILE *out, int cid, uint8_t kind, uint8_t ob,
                              const uint8_t *payload, size_t len,
                              struct libdeflate_compressor *c1,
                              struct libdeflate_compressor *c6) {
    OutBlock b;
    memset(&b, 0, sizeof(b));
    buf_init(&b.data); buf_init(&b.comp);
    if (buf_put(&b.data, payload, len) < 0) return -1;
    b.content_id = cid;
    b.content_type = 4;
    if (kind == 0) {
        b.method = CRAM_METHOD_RAW;
        if (buf_put(&b.comp, payload, len) < 0) return -1;
    } else if (kind == 1 || kind == 2) {
        size_t cap = len * 1.1 + 1024;
        uint8_t *tmp = (uint8_t *)malloc(cap);
        if (!tmp) return -1;
        size_t got = libdeflate_gzip_compress(kind == 1 ? c1 : c6, payload, len, tmp, cap);
        if (!got) { free(tmp); return -1; }
        b.method = CRAM_METHOD_GZIP;
        int rc = buf_put(&b.comp, tmp, got);
        free(tmp);
        if (rc < 0) return -1;
    } else {
        int m = (int)(ob & (RANS_ORDER_PACK | RANS_ORDER_RLE | RANS_ORDER_STRIPE | 1));
        unsigned int osz = 0;
        unsigned char *c = rans_compress_to_4x16((unsigned char *)payload, (unsigned int)len, NULL, &osz, m | RANS_ORDER_SIMD_AUTO);
        if (!c) return -1;
        b.method = CRAM_METHOD_RANS_Nx16;
        int rc = buf_put(&b.comp, c, osz);
        free(c);
        if (rc < 0) return -1;
    }
    int rc = write_block(out, &b);
    outblock_free(&b);
    return rc;
}

int cram_recipe_rebuild_file(const char *bam_path, const char *ref_path, const char *recipe_path, const char *out_path) {
    FILE *rf = fopen(recipe_path, "rb");
    if (!rf) { fprintf(stderr, "rebuild: cannot open recipe\n"); return -1; }
    uint8_t idx4[4];
    if (fread(idx4, 1, 4, rf) != 4) { fprintf(stderr, "rebuild: short recipe\n"); fclose(rf); return -1; }
    char magic[4];
    if (fread(magic, 1, 4, rf) != 4 || memcmp(magic, "CRR1", 4) != 0) { fprintf(stderr, "rebuild: bad recipe magic\n"); fclose(rf); return -1; }
    RBlob filedef, hdr_cont, eof;
    if (rb_blob(rf, &filedef) < 0) return -1;
    if (rb_blob(rf, &hdr_cont) < 0) return -1;
    uint32_t ncont = 0;
    if (rb_u32(rf, &ncont) < 0) return -1;

    BamReader br;
    if (bam_open(&br, bam_path) < 0) { fprintf(stderr, "rebuild: cannot open BAM\n"); return -1; }
    char **rg_ids = NULL; int n_rg = 0;
    parse_rg_ids(br.text, br.text_len, &rg_ids, &n_rg);
    RefDB refdb;
    if (refdb_open(&refdb, ref_path) < 0) { fprintf(stderr, "rebuild: cannot open ref\n"); return -1; }
    const uint8_t *ref = NULL; size_t ref_len = 0;

    struct libdeflate_compressor *c1 = libdeflate_alloc_compressor(1);
    struct libdeflate_compressor *c6 = libdeflate_alloc_compressor(6);

    FILE *out = fopen(out_path, "wb");
    if (!out) { fprintf(stderr, "rebuild: cannot open output\n"); return -1; }
    if (fwrite(filedef.p, 1, filedef.len, out) != filedef.len) return -1;
    rb_free(&filedef);
    if (fwrite(hdr_cont.p, 1, hdr_cont.len, out) != hdr_cont.len) return -1;
    rb_free(&hdr_cont);

    for (uint32_t ci = 0; ci < ncont; ci++) {
        uint32_t nrec = 0;
        if (rb_u32(rf, &nrec) < 0) return -1;
        RBlob chdr, comp_blk, slice_blk, core_blk;
        if (rb_blob(rf, &chdr) < 0 || rb_blob(rf, &comp_blk) < 0 || rb_blob(rf, &slice_blk) < 0 || rb_blob(rf, &core_blk) < 0) return -1;
        uint32_t next = 0;
        if (rb_u32(rf, &next) < 0) return -1;
        int *cids = (int *)malloc(sizeof(int) * (next ? next : 1));
        uint8_t *kinds = (uint8_t *)malloc(next ? next : 1);
        uint8_t *obs = (uint8_t *)malloc(next ? next : 1);
        for (uint32_t i = 0; i < next; i++) {
            uint32_t cid; uint8_t kind;
            if (rb_u32(rf, &cid) < 0) return -1;
            if (fread(&kind, 1, 1, rf) != 1) return -1;
            cids[i] = (int)cid; kinds[i] = kind; obs[i] = 0;
            if (kind == 3) { if (fread(&obs[i], 1, 1, rf) != 1) return -1; }
        }
        /* Read BAM records for this slice. */
        BamRec *recs = (BamRec *)calloc(nrec ? nrec : 1, sizeof(BamRec));
        int64_t min_start = INT64_MAX;
        for (uint32_t i = 0; i < nrec; i++) {
            int rc = bam_read_record(&br, &recs[i]);
            if (rc <= 0) { fprintf(stderr, "rebuild: BAM short read at container %u rec %u\n", ci, i); return -1; }
            if (recs[i].refID >= 0) {
                int64_t s = (int64_t)recs[i].pos + 1;
                if (s < min_start) min_start = s;
            }
        }
        int32_t slice_start = (min_start == INT64_MAX) ? 1 : (int32_t)min_start;
        int sref = -1;
        for (uint32_t i = 0; i < nrec; i++) { if (recs[i].refID >= 0) { sref = recs[i].refID; break; } }
        ref = NULL; ref_len = 0;
        if (sref >= 0) {
            if (sref >= br.n_ref) { fprintf(stderr, "rebuild: bad refID %d c%u\n", sref, ci); return -1; }
            int ridx = refdb_find(&refdb, br.refs[sref].name);
            if (ridx < 0) { fprintf(stderr, "rebuild: ref %s not found c%u\n", br.refs[sref].name, ci); return -1; }
            if (refdb_load(&refdb, ridx) < 0) { fprintf(stderr, "rebuild: cannot load ref %s c%u\n", br.refs[sref].name, ci); return -1; }
            ref = refdb.contigs[ridx].seq; ref_len = refdb.contigs[ridx].seq_len;
        }
        /* Parse stored compression header payload. */
        int m, t, cid0; const uint8_t *ch_payload = NULL; size_t ch_cs = 0, ch_us = 0;
        if (rb_parse_block(comp_blk.p, comp_blk.len, &m, &t, &cid0, &ch_payload, &ch_cs, &ch_us) < 0) { fprintf(stderr, "rebuild: bad comp block\n"); return -1; }
        CompHdr h;
        if (parse_compression_header(ch_payload, ch_us, &h) < 0) { fprintf(stderr, "rebuild: comp header parse failed c%u\n", ci); return -1; }
        SliceData sd;
        slice_data_init(&sd);
        if (encode_slice_records(&sd, recs, (int)nrec, 0, ref, ref_len, slice_start, rg_ids, n_rg) < 0) { fprintf(stderr, "rebuild: slice encode failed c%u\n", ci); return -1; }
        for (uint32_t i = 0; i < nrec; i++) bamrec_free(&recs[i]);
        free(recs);

        /* Write container header, then header blocks + core block. */
        if (fwrite(chdr.p, 1, chdr.len, out) != chdr.len) return -1;
        if (fwrite(comp_blk.p, 1, comp_blk.len, out) != comp_blk.len) return -1;
        if (fwrite(slice_blk.p, 1, slice_blk.len, out) != slice_blk.len) return -1;
        if (fwrite(core_blk.p, 1, core_blk.len, out) != core_blk.len) return -1;
        size_t data_written = comp_blk.len + slice_blk.len + core_blk.len;
        for (uint32_t i = 0; i < next; i++) {
            const uint8_t *payload = NULL; size_t plen = 0;
            if (rb_find_payload(cids[i], &sd, &h, &payload, &plen) < 0) {
                fprintf(stderr, "rebuild: no series for c%u cid=%d\n", ci, cids[i]);
                return -1;
            }
            long before = ftell(out);
            if (rb_write_ext_block(out, cids[i], kinds[i], obs[i], payload, plen, c1, c6) < 0) { fprintf(stderr, "rebuild: block write failed c%u cid=%d\n", ci, cids[i]); return -1; }
            data_written += (size_t)(ftell(out) - before);
        }
        int32_t want_len = (int32_t)((uint32_t)chdr.p[0] | ((uint32_t)chdr.p[1]<<8) | ((uint32_t)chdr.p[2]<<16) | ((uint32_t)chdr.p[3]<<24));
        if ((int64_t)data_written != (int64_t)want_len) {
            fprintf(stderr, "rebuild: container %u length mismatch got=%zu want=%d\n", ci, data_written, want_len);
            return -1;
        }
        comphdr_free(&h);
        slice_data_free(&sd);
        rb_free(&chdr); rb_free(&comp_blk); rb_free(&slice_blk); rb_free(&core_blk);
        free(cids); free(kinds); free(obs);
    }
    if (rb_blob(rf, &eof) < 0) return -1;
    if (fwrite(eof.p, 1, eof.len, out) != eof.len) return -1;
    rb_free(&eof);
    fclose(rf); fclose(out);
    bam_close(&br);
    refdb_free(&refdb);
    libdeflate_free_compressor(c1);
    libdeflate_free_compressor(c6);
    return 0;
}
