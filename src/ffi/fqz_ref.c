// Reference-relative FASTQ sequence coder (FQZ9 v3, ported from B10).
//
// Exports:
//   fqz_ref_prepare_ref(ref_path, fai_path, out, cap) -> meta blob length (>0) or negative error
//   fqz_ref_enc_seq(raw, hdr_off, hdr_lens, seq_off, seq_lens, n, total_bases,
//                   ref_path, fai_path, paf_path, meta_out, meta_cap, meta_len_out,
//                   ok_order, out, out_cap) -> seq section length or error
//   fqz_ref_dec_seq(sec, sec_len, ref_path, fai_path, meta, meta_len, n, total_bases,
//                   ok_order, lens_out, seq_out, seq_cap) -> 0 or negative error
//   fqz_ref_last_need() -> required buffer length after FR_ERR_CAP
//
// Meta blob (FRF1): "FRF1" | sha256[32] | u32 n_contigs | per contig:
//   u32 name_len | name | u64 len. All integers little-endian.
// The sequence section uses a 32-bit range coder with adaptive models over
// PAF primary/supplementary alignments (cs:Z: short tags) and an order-12
// context model for unaligned bases. Encode loads/hashes the reference once,
// writes the FRF1 meta blob, and verifies every PAF match run and mismatch
// reference base against the reference (rejecting stale/false PAF cs tags as
// FR_ERR_PAF). Decode needs the reference FASTA (or its .fai alongside it) and
// verifies the full-file SHA-256 and contig table.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fqz_ref_rc.h"

enum {
    FR_OK = 0,
    FR_ERR_INVALID = -1,
    FR_ERR_IO = -2,
    FR_ERR_PAF = -3,
    FR_ERR_BASE = -4,
    FR_ERR_CONTIG = -5,
    FR_ERR_SHA = -6,
    FR_ERR_CAP = -7,
    FR_ERR_DECODE = -8,
    FR_ERR_FASTA = -9,
    FR_ERR_NOMEM = -10,
    FR_ERR_FAI = -11
};

static uint64_t g_last_need = 0;

int64_t fqz_ref_last_need(void) { return (int64_t)g_last_need; }

// ------------------------- SHA-256 -------------------------
typedef struct {
    uint32_t state[8];
    uint64_t total;
    uint8_t buf[64];
    size_t buflen;
} Sha256;

static inline uint32_t rotr32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static const uint32_t SHA_K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static void sha256_transform(uint32_t state[8], const uint8_t block[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[4 * i] << 24) | ((uint32_t)block[4 * i + 1] << 16) |
               ((uint32_t)block[4 * i + 2] << 8) | (uint32_t)block[4 * i + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + SHA_K[i] + w[i];
        uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

static void sha256_init(Sha256 *c) {
    c->state[0] = 0x6a09e667u; c->state[1] = 0xbb67ae85u;
    c->state[2] = 0x3c6ef372u; c->state[3] = 0xa54ff53au;
    c->state[4] = 0x510e527fu; c->state[5] = 0x9b05688cu;
    c->state[6] = 0x1f83d9abu; c->state[7] = 0x5be0cd19u;
    c->total = 0;
    c->buflen = 0;
}

static void sha256_update(Sha256 *c, const uint8_t *data, size_t len) {
    c->total += (uint64_t)len;
    if (c->buflen) {
        size_t take = 64 - c->buflen;
        if (take > len) take = len;
        memcpy(c->buf + c->buflen, data, take);
        c->buflen += take;
        data += take;
        len -= take;
        if (c->buflen == 64) {
            sha256_transform(c->state, c->buf);
            c->buflen = 0;
        }
    }
    while (len >= 64) {
        sha256_transform(c->state, data);
        data += 64;
        len -= 64;
    }
    if (len) {
        memcpy(c->buf, data, len);
        c->buflen = len;
    }
}

static void sha256_final(Sha256 *c, uint8_t out[32]) {
    uint64_t bits = c->total * 8u;
    size_t i = c->buflen;
    c->buf[i++] = 0x80;
    if (i > 56) {
        while (i < 64) c->buf[i++] = 0;
        sha256_transform(c->state, c->buf);
        i = 0;
    }
    while (i < 56) c->buf[i++] = 0;
    for (int j = 0; j < 8; j++) c->buf[63 - j] = (uint8_t)(bits >> (8 * j));
    sha256_transform(c->state, c->buf);
    for (int j = 0; j < 4; j++) {
        out[j] = (uint8_t)(c->state[0] >> (24 - j * 8));
        out[4 + j] = (uint8_t)(c->state[1] >> (24 - j * 8));
        out[8 + j] = (uint8_t)(c->state[2] >> (24 - j * 8));
        out[12 + j] = (uint8_t)(c->state[3] >> (24 - j * 8));
        out[16 + j] = (uint8_t)(c->state[4] >> (24 - j * 8));
        out[20 + j] = (uint8_t)(c->state[5] >> (24 - j * 8));
        out[24 + j] = (uint8_t)(c->state[6] >> (24 - j * 8));
        out[28 + j] = (uint8_t)(c->state[7] >> (24 - j * 8));
    }
}

static int sha256_file(const char *path, uint8_t out[32]) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return FR_ERR_IO;
    uint8_t *buf = (uint8_t *)malloc(1u << 20);
    if (!buf) { close(fd); return FR_ERR_NOMEM; }
    Sha256 c;
    sha256_init(&c);
    int rc = FR_OK;
    for (;;) {
        ssize_t r = read(fd, buf, 1u << 20);
        if (r < 0) {
            if (errno == EINTR) continue;
            rc = FR_ERR_IO;
            break;
        }
        if (r == 0) break;
        sha256_update(&c, buf, (size_t)r);
    }
    free(buf);
    close(fd);
    if (rc == FR_OK) sha256_final(&c, out);
    return rc;
}

// ------------------------- base helpers -------------------------
static inline int base_code_any(char c) {
    switch (c) {
        case 'A': case 'a': return 0;
        case 'C': case 'c': return 1;
        case 'G': case 'g': return 2;
        case 'T': case 't': return 3;
        default: return 4;
    }
}

static inline int base_code_cs(char c) {
    switch (c) {
        case 'A': case 'a': return 0;
        case 'C': case 'c': return 1;
        case 'G': case 'g': return 2;
        case 'T': case 't': return 3;
        case 'N': case 'n': return 4;
        default: return -1;
    }
}

static inline int base_code_strict(uint8_t c) {
    switch (c) {
        case 'A': return 0;
        case 'C': return 1;
        case 'G': return 2;
        case 'T': return 3;
        default: return -1;
    }
}

static const char BASECH[5] = {'A', 'C', 'G', 'T', 'N'};

static inline int bits_for(uint64_t n) {
    if (n <= 1) return 0;
    uint64_t x = n - 1;
    int b = 0;
    while (x) { b++; x >>= 1; }
    return b;
}

static inline void put_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static inline uint32_t get_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void put_u64_le(uint8_t *p, uint64_t v) {
    for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i));
}
static inline uint64_t get_u64_le(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}

// ------------------------- reference index -------------------------
typedef struct {
    char *name;
    uint64_t len, offset, linebases, linewidth;
} RefContig;

typedef struct {
    RefContig *e;
    size_t n, cap;
} RefIndex;

static void idx_init(RefIndex *x) { memset(x, 0, sizeof(*x)); }

static void idx_free(RefIndex *x) {
    for (size_t i = 0; i < x->n; i++) free(x->e[i].name);
    free(x->e);
    memset(x, 0, sizeof(*x));
}

static int idx_push(RefIndex *x, const char *name, size_t nlen, uint64_t len, uint64_t off, uint64_t lb, uint64_t lw) {
    if (x->n == x->cap) {
        size_t nc = x->cap ? x->cap * 2 : 64;
        RefContig *ne = (RefContig *)realloc(x->e, nc * sizeof(RefContig));
        if (!ne) return FR_ERR_NOMEM;
        x->e = ne;
        x->cap = nc;
    }
    char *nm = (char *)malloc(nlen + 1);
    if (!nm) return FR_ERR_NOMEM;
    memcpy(nm, name, nlen);
    nm[nlen] = 0;
    x->e[x->n].name = nm;
    x->e[x->n].len = len;
    x->e[x->n].offset = off;
    x->e[x->n].linebases = lb;
    x->e[x->n].linewidth = lw;
    x->n++;
    return FR_OK;
}

typedef struct {
    const char *key;
    size_t klen;
    int val;
} SEnt;

typedef struct {
    SEnt *e;
    size_t cap;
} SMap;

static uint64_t hash_bytes(const char *s, size_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) {
        h ^= (uint8_t)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static int smap_init(SMap *m, size_t n) {
    size_t cap = 16;
    while (cap < n * 4 + 8) cap <<= 1;
    m->e = (SEnt *)calloc(cap, sizeof(SEnt));
    if (!m->e) return FR_ERR_NOMEM;
    m->cap = cap;
    return FR_OK;
}

static void smap_free(SMap *m) { free(m->e); m->e = NULL; m->cap = 0; }

static int smap_get(const SMap *m, const char *key, size_t klen) {
    size_t mask = m->cap - 1;
    size_t i = (size_t)hash_bytes(key, klen) & mask;
    while (m->e[i].key) {
        if (m->e[i].klen == klen && memcmp(m->e[i].key, key, klen) == 0) return m->e[i].val;
        i = (i + 1) & mask;
    }
    return -1;
}

static void smap_put(SMap *m, const char *key, size_t klen, int val) {
    size_t mask = m->cap - 1;
    size_t i = (size_t)hash_bytes(key, klen) & mask;
    while (m->e[i].key) {
        if (m->e[i].klen == klen && memcmp(m->e[i].key, key, klen) == 0) {
            m->e[i].val = val;
            return;
        }
        i = (i + 1) & mask;
    }
    m->e[i].key = key;
    m->e[i].klen = klen;
    m->e[i].val = val;
}

static int check_dup_names(const RefIndex *idx) {
    SMap m;
    int rc = smap_init(&m, idx->n);
    if (rc) return rc;
    for (size_t i = 0; i < idx->n; i++) {
        size_t kl = strlen(idx->e[i].name);
        if (smap_get(&m, idx->e[i].name, kl) >= 0) { rc = FR_ERR_FASTA; break; }
        smap_put(&m, idx->e[i].name, kl, (int)i);
    }
    smap_free(&m);
    return rc;
}

static int load_fai_file(const char *path, RefIndex *idx) {
    FILE *f = fopen(path, "rb");
    if (!f) return FR_ERR_FAI;
    char *line = NULL;
    size_t lcap = 0;
    ssize_t n;
    int rc = FR_OK;
    while ((n = getline(&line, &lcap, f)) > 0) {
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n == 0) continue;
        char *p = line;
        char *tab = strchr(p, '\t');
        if (!tab) { rc = FR_ERR_FAI; break; }
        *tab = 0;
        size_t nlen = strlen(p);
        if (nlen == 0 || nlen > 65535) { rc = FR_ERR_FAI; break; }
        uint64_t v[4];
        char *q = tab + 1;
        int ok = 1;
        for (int k = 0; k < 4; k++) {
            if (*q < '0' || *q > '9') { ok = 0; break; }
            errno = 0;
            char *e = NULL;
            unsigned long long val = strtoull(q, &e, 10);
            if (e == q || errno != 0) { ok = 0; break; }
            v[k] = (uint64_t)val;
            if (k < 3) {
                if (*e != '\t') { ok = 0; break; }
                q = e + 1;
            } else if (*e != 0) {
                ok = 0;
                break;
            }
        }
        if (!ok) { rc = FR_ERR_FAI; break; }
        if (v[0] == 0) {
            if (v[2] != 0 && v[3] < v[2]) { rc = FR_ERR_FAI; break; }
        } else {
            if (v[2] == 0 || v[3] < v[2]) { rc = FR_ERR_FAI; break; }
        }
        rc = idx_push(idx, p, nlen, v[0], v[1], v[2], v[3]);
        if (rc) break;
    }
    free(line);
    fclose(f);
    if (rc == FR_OK && idx->n == 0) rc = FR_ERR_FAI;
    return rc;
}

static int validate_fai(const RefIndex *idx, const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return FR_ERR_IO;
    struct stat st;
    if (fstat(fd, &st) != 0) { close(fd); return FR_ERR_IO; }
    uint64_t fsize = (uint64_t)st.st_size;
    int rc = FR_OK;
    for (size_t i = 0; i < idx->n; i++) {
        const RefContig *e = &idx->e[i];
        if (e->len == 0) {
            if (e->offset > fsize) { rc = FR_ERR_FAI; break; }
            continue;
        }
        if (e->linebases == 0 || e->linewidth < e->linebases) { rc = FR_ERR_FAI; break; }
        if (e->offset >= fsize) { rc = FR_ERR_FAI; break; }
        uint64_t lines = (e->len + e->linebases - 1) / e->linebases;
        if (lines == 0) { rc = FR_ERR_FAI; break; }
        uint64_t last_bases = e->len - (lines - 1) * e->linebases;
        uint64_t step = lines - 1;
        if (e->linewidth != 0 && step > (UINT64_MAX - e->offset) / e->linewidth) { rc = FR_ERR_FAI; break; }
        uint64_t end_off = e->offset + step * e->linewidth + last_bases;
        if (end_off > fsize) { rc = FR_ERR_FAI; break; }
        if (e->offset > 0) {
            char c;
            if (pread(fd, &c, 1, (off_t)(e->offset - 1)) != 1 || c != '\n') { rc = FR_ERR_FAI; break; }
        }
        char c0;
        if (pread(fd, &c0, 1, (off_t)e->offset) != 1 || c0 == '\n' || c0 == '\r' || c0 == '>') { rc = FR_ERR_FAI; break; }
        if (lines > 1) {
            char cn;
            if (pread(fd, &cn, 1, (off_t)(e->offset + e->linewidth - 1)) != 1 || cn != '\n') { rc = FR_ERR_FAI; break; }
        }
    }
    close(fd);
    return rc;
}

typedef struct {
    int have_contig;
    char *cname;
    size_t cname_cap;
    uint64_t clen, coff, clb, clw;
    int seq_seen;
    int last_short;
} ScanState;

static int scan_line(ScanState *s, RefIndex *idx, const char *line, size_t tlen, uint64_t raw_len, uint64_t line_start) {
    if (tlen == 0) {
        if (s->have_contig && s->seq_seen && s->clen > 0) return FR_ERR_FASTA;
        return FR_OK;
    }
    if (line[0] == '>') {
        if (s->have_contig) {
            int rc = idx_push(idx, s->cname, strlen(s->cname), s->clen, s->coff, s->clb, s->clw);
            if (rc) return rc;
            s->have_contig = 0;
        }
        size_t n0 = 1, n1 = 1;
        while (n1 < tlen && line[n1] != ' ' && line[n1] != '\t') n1++;
        if (n1 == n0) return FR_ERR_FASTA;
        size_t nl = n1 - n0;
        if (nl > 65535) return FR_ERR_FASTA;
        if (nl + 1 > s->cname_cap) {
            size_t nc = nl + 1;
            if (nc < 256) nc = 256;
            char *nn = (char *)realloc(s->cname, nc);
            if (!nn) return FR_ERR_NOMEM;
            s->cname = nn;
            s->cname_cap = nc;
        }
        memcpy(s->cname, line + n0, nl);
        s->cname[nl] = 0;
        s->have_contig = 1;
        s->clen = 0;
        s->coff = line_start + raw_len + 1;
        s->clb = 0;
        s->clw = 0;
        s->seq_seen = 0;
        s->last_short = 0;
        return FR_OK;
    }
    if (!s->have_contig) return FR_ERR_FASTA;
    if (s->last_short) return FR_ERR_FASTA;
    if (!s->seq_seen) {
        s->coff = line_start;
        s->clb = tlen;
        s->clw = raw_len + 1;
        s->seq_seen = 1;
    } else {
        if (tlen > s->clb) return FR_ERR_FASTA;
        if (tlen == s->clb) {
            if (raw_len + 1 != s->clw) return FR_ERR_FASTA;
        }
    }
    if (tlen < s->clb) s->last_short = 1;
    s->clen += tlen;
    return FR_OK;
}

static int scan_fasta_file(const char *path, RefIndex *idx, uint8_t sha_out[32]) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return FR_ERR_IO;
    const size_t CH = 1u << 22;
    uint8_t *buf = (uint8_t *)malloc(CH);
    if (!buf) { close(fd); return FR_ERR_NOMEM; }
    Sha256 sc;
    sha256_init(&sc);
    char *line = NULL;
    size_t lcap = 0, llen = 0;
    ScanState s;
    memset(&s, 0, sizeof(s));
    uint64_t file_off = 0, line_start = 0;
    int rc = FR_OK;
    for (;;) {
        ssize_t r = read(fd, buf, CH);
        if (r < 0) {
            if (errno == EINTR) continue;
            rc = FR_ERR_IO;
            break;
        }
        if (r == 0) break;
        sha256_update(&sc, buf, (size_t)r);
        for (ssize_t i = 0; i < r; i++) {
            uint8_t ch = buf[i];
            if (ch != '\n') {
                if (llen == lcap) {
                    size_t nc = lcap ? lcap * 2 : 4096;
                    char *nl = (char *)realloc(line, nc);
                    if (!nl) { rc = FR_ERR_NOMEM; break; }
                    line = nl;
                    lcap = nc;
                }
                if (llen >= 16u * 1024u * 1024u) { rc = FR_ERR_FASTA; break; }
                line[llen++] = (char)ch;
                continue;
            }
            uint64_t raw_len = (uint64_t)llen;
            size_t tlen = llen;
            if (tlen > 0 && line[tlen - 1] == '\r') tlen--;
            rc = scan_line(&s, idx, line, tlen, raw_len, line_start);
            if (rc) break;
            llen = 0;
            line_start = file_off + (uint64_t)i + 1;
        }
        if (rc) break;
        file_off += (uint64_t)r;
    }
    if (rc == FR_OK && llen > 0) {
        uint64_t raw_len = (uint64_t)llen;
        size_t tlen = llen;
        if (tlen > 0 && line[tlen - 1] == '\r') tlen--;
        rc = scan_line(&s, idx, line, tlen, raw_len, line_start);
    }
    if (rc == FR_OK && s.have_contig) {
        if (!s.seq_seen) {
            s.coff = line_start;
            s.clb = 1;
            s.clw = 1;
        }
        rc = idx_push(idx, s.cname, strlen(s.cname), s.clen, s.coff, s.clb, s.clw);
    }
    if (rc == FR_OK && idx->n == 0) rc = FR_ERR_FASTA;
    free(s.cname);
    free(line);
    free(buf);
    close(fd);
    if (rc == FR_OK) sha256_final(&sc, sha_out);
    return rc;
}

static int load_ref(const char *ref_path, const char *fai_path, RefIndex *idx_out, uint8_t sha_out[32]) {
    idx_init(idx_out);
    memset(sha_out, 0, 32);
    if (!ref_path || !ref_path[0]) return FR_ERR_IO;
    char fai_buf[4096];
    const char *use_fai = NULL;
    if (fai_path && fai_path[0]) {
        use_fai = fai_path;
    } else {
        size_t rl = strlen(ref_path);
        if (rl + 5 < sizeof(fai_buf)) {
            memcpy(fai_buf, ref_path, rl);
            memcpy(fai_buf + rl, ".fai", 5);
            struct stat st;
            if (stat(fai_buf, &st) == 0 && S_ISREG(st.st_mode)) use_fai = fai_buf;
        }
    }
    int rc;
    if (use_fai) {
        rc = load_fai_file(use_fai, idx_out);
        if (rc == FR_OK) rc = validate_fai(idx_out, ref_path);
        if (rc == FR_OK) rc = sha256_file(ref_path, sha_out);
    } else {
        rc = scan_fasta_file(ref_path, idx_out, sha_out);
    }
    if (rc == FR_OK) rc = check_dup_names(idx_out);
    if (rc) {
        idx_free(idx_out);
        return rc;
    }
    return FR_OK;
}

// ------------------------- meta blob -------------------------
#define META_MAGIC "FRF1"
#define META_HDR_LEN 40u

static int serialize_meta(const RefIndex *idx, const uint8_t sha[32], uint8_t *out, size_t cap) {
    uint64_t need = META_HDR_LEN;
    for (size_t i = 0; i < idx->n; i++) {
        need += 4 + strlen(idx->e[i].name) + 8;
        if (need > (uint64_t)SIZE_MAX) return FR_ERR_INVALID;
    }
    g_last_need = need;
    if (!out || (uint64_t)cap < need) return FR_ERR_CAP;
    uint8_t *p = out;
    memcpy(p, META_MAGIC, 4);
    p += 4;
    memcpy(p, sha, 32);
    p += 32;
    put_u32_le(p, (uint32_t)idx->n);
    p += 4;
    for (size_t i = 0; i < idx->n; i++) {
        size_t nl = strlen(idx->e[i].name);
        put_u32_le(p, (uint32_t)nl);
        p += 4;
        memcpy(p, idx->e[i].name, nl);
        p += nl;
        put_u64_le(p, idx->e[i].len);
        p += 8;
    }
    return FR_OK;
}

static int parse_meta(const uint8_t *meta, size_t meta_len, RefIndex *out, uint8_t sha_out[32]) {
    idx_init(out);
    if (!meta || meta_len < META_HDR_LEN) return FR_ERR_CONTIG;
    if (memcmp(meta, META_MAGIC, 4) != 0) return FR_ERR_CONTIG;
    memcpy(sha_out, meta + 4, 32);
    uint32_t n = get_u32_le(meta + 36);
    if (n == 0 || n > 10000000u) return FR_ERR_CONTIG;
    size_t pos = META_HDR_LEN;
    for (uint32_t i = 0; i < n; i++) {
        if (pos + 4 > meta_len) { idx_free(out); return FR_ERR_CONTIG; }
        uint32_t nl = get_u32_le(meta + pos);
        pos += 4;
        if (nl == 0 || nl > 65535 || pos + nl + 8 > meta_len) { idx_free(out); return FR_ERR_CONTIG; }
        const char *nm = (const char *)(meta + pos);
        pos += nl;
        uint64_t len = get_u64_le(meta + pos);
        pos += 8;
        int rc = idx_push(out, nm, nl, len, 0, 0, 0);
        if (rc) { idx_free(out); return rc; }
    }
    if (pos != meta_len) { idx_free(out); return FR_ERR_CONTIG; }
    return FR_OK;
}

int64_t fqz_ref_prepare_ref(const char *ref_path, const char *fai_path, uint8_t *out, size_t cap) {
    g_last_need = 0;
    RefIndex idx;
    uint8_t sha[32];
    int rc = load_ref(ref_path, fai_path, &idx, sha);
    if (rc) return rc;
    rc = serialize_meta(&idx, sha, out, cap);
    idx_free(&idx);
    if (rc != FR_OK) return rc;
    return (int64_t)g_last_need;
}

// ------------------------- resolve reference for decode -------------------------
static int resolve_ref(const char *ref_path, const char *fai_path, const uint8_t *meta, size_t meta_len,
                       RefIndex *ordered_out, int *fd_out) {
    if (!ref_path || !ref_path[0]) return FR_ERR_IO;
    RefIndex meta_idx;
    uint8_t meta_sha[32];
    int rc = parse_meta(meta, meta_len, &meta_idx, meta_sha);
    if (rc) return rc;
    RefIndex local;
    idx_init(&local);
    uint8_t sha[32];
    memset(sha, 0, sizeof(sha));
    char fai_buf[4096];
    const char *use_fai = NULL;
    if (fai_path && fai_path[0]) {
        use_fai = fai_path;
    } else {
        size_t rl = strlen(ref_path);
        if (rl + 5 < sizeof(fai_buf)) {
            memcpy(fai_buf, ref_path, rl);
            memcpy(fai_buf + rl, ".fai", 5);
            struct stat st;
            if (stat(fai_buf, &st) == 0 && S_ISREG(st.st_mode)) use_fai = fai_buf;
        }
    }
    if (use_fai) {
        rc = load_fai_file(use_fai, &local);
        if (rc == FR_OK) rc = validate_fai(&local, ref_path);
        if (rc == FR_OK) rc = sha256_file(ref_path, sha);
    } else {
        rc = scan_fasta_file(ref_path, &local, sha);
    }
    if (rc == FR_OK) rc = check_dup_names(&local);
    SMap lmap;
    memset(&lmap, 0, sizeof(lmap));
    if (rc == FR_OK) rc = smap_init(&lmap, local.n);
    if (rc == FR_OK) {
        for (size_t i = 0; i < local.n; i++) {
            size_t kl = strlen(local.e[i].name);
            smap_put(&lmap, local.e[i].name, kl, (int)i);
        }
        if (local.n != meta_idx.n) {
            rc = FR_ERR_CONTIG;
        } else {
            for (size_t i = 0; i < meta_idx.n; i++) {
                const char *nm = meta_idx.e[i].name;
                int li = smap_get(&lmap, nm, strlen(nm));
                if (li < 0 || local.e[li].len != meta_idx.e[i].len) {
                    rc = FR_ERR_CONTIG;
                    break;
                }
            }
        }
    }
    if (rc == FR_OK && memcmp(sha, meta_sha, 32) != 0) rc = FR_ERR_SHA;
    if (rc == FR_OK) {
        idx_init(ordered_out);
        for (size_t i = 0; i < meta_idx.n; i++) {
            int li = smap_get(&lmap, meta_idx.e[i].name, strlen(meta_idx.e[i].name));
            const RefContig *le = &local.e[li];
            rc = idx_push(ordered_out, meta_idx.e[i].name, strlen(meta_idx.e[i].name), le->len, le->offset,
                          le->linebases, le->linewidth);
            if (rc) { idx_free(ordered_out); break; }
        }
    }
    smap_free(&lmap);
    idx_free(&local);
    idx_free(&meta_idx);
    if (rc) return rc;
    int fd = open(ref_path, O_RDONLY);
    if (fd < 0) { idx_free(ordered_out); return FR_ERR_IO; }
    *fd_out = fd;
    return FR_OK;
}

// ------------------------- models -------------------------
enum {
    ST_READLEN = 0, ST_META, ST_TID, ST_STRAND, ST_TSTART, ST_CLIP, ST_NEVENTS, ST_MATCHRUN,
    ST_EVENTTYPE, ST_MISMATCH, ST_INSLEN, ST_INSBASE, ST_DELLEN, ST_ORDERK, ST_N
};

typedef struct {
    int tid_is_fm;
    int tid_bits;
    UM len_model;
    uint16_t has_aln_prob;
    UM naln_model;
    FM tid_model;
    uint16_t strand_prob;
    UM clip_model[2];
    UM nevents_model;
    UM match_model[4];
    FM event_model[4];
    FM mm_model[5];
    UM ins_len_model;
    UM del_len_model;
    FM ins_base_model[5];
    OKModel ok;
    int ok_ok;
} Models;

static int models_init(Models *M, int n_contigs, const RefIndex *fai, int ok_order) {
    memset(M, 0, sizeof(*M));
    um_init(&M->len_model);
    M->has_aln_prob = 1024;
    um_init(&M->naln_model);
    if (n_contigs <= 256) {
        M->tid_is_fm = 1;
        uint16_t *tf = (uint16_t *)malloc(sizeof(uint16_t) * (size_t)n_contigs);
        if (!tf) return FR_ERR_NOMEM;
        for (int i = 0; i < n_contigs; i++) {
            uint64_t v = 1 + (fai->e[i].len >> 24);
            if (v > 60000) v = 60000;
            tf[i] = (uint16_t)v;
        }
        fm_init(&M->tid_model, n_contigs, tf, 8192);
        free(tf);
    } else {
        M->tid_is_fm = 0;
        M->tid_bits = bits_for((uint64_t)n_contigs);
        fm_init(&M->tid_model, 1, NULL, 8192);
    }
    M->strand_prob = 1024;
    um_init(&M->clip_model[0]);
    um_init(&M->clip_model[1]);
    um_init(&M->nevents_model);
    for (int i = 0; i < 4; i++) um_init(&M->match_model[i]);
    uint16_t ev_init[3] = {3, 2, 2};
    for (int i = 0; i < 4; i++) fm_init(&M->event_model[i], 3, ev_init, 4096);
    uint16_t mm3[3] = {1, 1, 1};
    uint16_t mm4[4] = {1, 1, 1, 1};
    for (int i = 0; i < 4; i++) fm_init(&M->mm_model[i], 3, mm3, 4096);
    fm_init(&M->mm_model[4], 4, mm4, 4096);
    um_init(&M->ins_len_model);
    um_init(&M->del_len_model);
    for (int i = 0; i < 5; i++) {
        uint16_t ib[4] = {1, 1, 1, 1};
        if (i < 4) ib[i] = 2;
        fm_init(&M->ins_base_model[i], 4, ib, 4096);
    }
    if (ok_order < 0 || ok_order > 12) return FR_ERR_INVALID;
    if (ok_init(&M->ok, ok_order) != 0) return FR_ERR_NOMEM;
    M->ok_ok = 1;
    return FR_OK;
}

static void models_free(Models *M) {
    if (M->ok_ok) ok_free(&M->ok);
    M->ok_ok = 0;
}

// ------------------------- PAF parse -------------------------
typedef struct {
    int tid;
    uint64_t tstart, tend;
    int rev;
    uint64_t qs, qe;
    char *cs;
    char tp;
} Aln;

typedef struct {
    Aln *a;
    int n, cap;
} AlnList;

static int aln_push(AlnList *l, Aln a) {
    if (l->n == l->cap) {
        int nc = l->cap ? l->cap * 2 : 4;
        Aln *na = (Aln *)realloc(l->a, sizeof(Aln) * (size_t)nc);
        if (!na) return FR_ERR_NOMEM;
        l->a = na;
        l->cap = nc;
    }
    l->a[l->n++] = a;
    return FR_OK;
}

static int cmp_aln(const void *x, const void *y) {
    const Aln *a = (const Aln *)x, *b = (const Aln *)y;
    if (a->qs != b->qs) return a->qs < b->qs ? -1 : 1;
    if (a->qe != b->qe) return a->qe > b->qe ? -1 : 1;
    return 0;
}

typedef struct {
    const uint8_t *raw;
    const uint64_t *hdr_off;
    const uint32_t *hdr_lens;
    const uint64_t *seq_off;
    const uint32_t *seq_lens;
    uint64_t n_reads;
} ReadTable;

static void read_name(const ReadTable *rt, uint64_t ri, const char **name, size_t *nlen) {
    uint64_t ho = rt->hdr_off[ri] + 1;
    uint64_t hl = rt->hdr_lens[ri];
    uint64_t k = 0;
    while (k + 1 < hl && k < 65535) {
        uint8_t c = rt->raw[ho + k];
        if (c == ' ' || c == '\t') break;
        k++;
    }
    *name = (const char *)(rt->raw + ho);
    *nlen = (size_t)k;
}

static int parse_paf(const char *path, const ReadTable *rt, const RefIndex *meta, SMap *read_map, SMap *contig_map,
                     AlnList **out_lists, uint64_t *out_lines, uint64_t *out_sec, uint64_t *out_supp) {
    *out_lists = NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return FR_ERR_IO;
    AlnList *lists = (AlnList *)calloc((size_t)rt->n_reads, sizeof(AlnList));
    if (!lists) { fclose(f); return FR_ERR_NOMEM; }
    char *line = NULL;
    size_t lcap = 0;
    ssize_t n;
    uint64_t nlines = 0, nsec = 0, nsupp = 0;
    int rc = FR_OK;
    while ((n = getline(&line, &lcap, f)) > 0) {
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n == 0) continue;
        char *fields[32];
        int nf = 0;
        char *p = line;
        fields[nf++] = p;
        for (; *p && nf < 32; p++) {
            if (*p == '\t') {
                *p = 0;
                fields[nf++] = p + 1;
            }
        }
        if (nf < 12) { rc = FR_ERR_PAF; break; }
        const char *qname = fields[0];
        size_t qnlen = strlen(qname);
        char *qend = NULL;
        errno = 0;
        unsigned long long qlen = strtoull(fields[1], &qend, 10);
        if (qend == fields[1] || errno) { rc = FR_ERR_PAF; break; }
        unsigned long long qs = strtoull(fields[2], &qend, 10);
        if (qend == fields[2]) { rc = FR_ERR_PAF; break; }
        unsigned long long qe = strtoull(fields[3], &qend, 10);
        if (qend == fields[3]) { rc = FR_ERR_PAF; break; }
        int rev = fields[4][0] == '-';
        const char *tname = fields[5];
        unsigned long long tlen = strtoull(fields[6], &qend, 10);
        if (qend == fields[6]) { rc = FR_ERR_PAF; break; }
        unsigned long long tstart = strtoull(fields[7], &qend, 10);
        if (qend == fields[7]) { rc = FR_ERR_PAF; break; }
        unsigned long long tend = strtoull(fields[8], &qend, 10);
        if (qend == fields[8]) { rc = FR_ERR_PAF; break; }
        char *cs = NULL;
        char tp = 'P';
        for (int i = 12; i < nf; i++) {
            if (strncmp(fields[i], "cs:Z:", 5) == 0) cs = fields[i] + 5;
            else if (strncmp(fields[i], "tp:A:", 5) == 0) tp = fields[i][5];
        }
        int rid = smap_get(read_map, qname, qnlen);
        if (rid < 0) { rc = FR_ERR_PAF; break; }
        if (qlen != rt->seq_lens[rid]) { rc = FR_ERR_PAF; break; }
        if (!cs) { rc = FR_ERR_PAF; break; }
        int tid = smap_get(contig_map, tname, strlen(tname));
        if (tid < 0) { rc = FR_ERR_PAF; break; }
        if (tlen != meta->e[tid].len) { rc = FR_ERR_PAF; break; }
        nlines++;
        if (tp == 'S') { nsec++; continue; }
        if (tp == 'I' || tp == 'i') { nsupp++; continue; }
        if (qs >= qe || qs >= rt->seq_lens[rid] || qe > rt->seq_lens[rid]) { rc = FR_ERR_PAF; break; }
        if (tstart >= tend || tend > tlen) { rc = FR_ERR_PAF; break; }
        Aln a;
        a.tid = tid;
        a.tstart = tstart;
        a.tend = tend;
        a.rev = rev;
        a.qs = qs;
        a.qe = qe;
        a.cs = strdup(cs);
        if (!a.cs) { rc = FR_ERR_NOMEM; break; }
        a.tp = tp;
        rc = aln_push(&lists[rid], a);
        if (rc) { free(a.cs); break; }
    }
    free(line);
    fclose(f);
    if (rc == FR_OK) {
        for (uint64_t i = 0; i < rt->n_reads; i++) {
            if (lists[i].n > 1) qsort(lists[i].a, (size_t)lists[i].n, sizeof(Aln), cmp_aln);
        }
    } else {
        for (uint64_t i = 0; i < rt->n_reads; i++) {
            for (int k = 0; k < lists[i].n; k++) free(lists[i].a[k].cs);
            free(lists[i].a);
        }
        free(lists);
        return rc;
    }
    *out_lists = lists;
    *out_lines = nlines;
    *out_sec = nsec;
    *out_supp = nsupp;
    return FR_OK;
}

static void free_aln_lists(AlnList *lists, uint64_t n_reads) {
    if (!lists) return;
    for (uint64_t i = 0; i < n_reads; i++) {
        for (int k = 0; k < lists[i].n; k++) free(lists[i].a[k].cs);
        free(lists[i].a);
    }
    free(lists);
}

// ------------------------- reference window (decoder) -------------------------
typedef struct {
    int fd;
    const RefIndex *fai;
    int tid;
    uint64_t wstart;
    size_t wlen;
    uint8_t *buf;
    size_t cap;
    uint8_t *raw;
    size_t rawcap;
    size_t hint;
} RefWin;

static int refwin_init(RefWin *w, int fd, const RefIndex *fai) {
    memset(w, 0, sizeof(*w));
    w->fd = fd;
    w->fai = fai;
    w->tid = -1;
    w->cap = 1 << 18;
    w->buf = (uint8_t *)malloc(w->cap);
    w->rawcap = 1 << 18;
    w->raw = (uint8_t *)malloc(w->rawcap);
    if (!w->buf || !w->raw) {
        free(w->buf);
        free(w->raw);
        return FR_ERR_NOMEM;
    }
    return FR_OK;
}

static void refwin_free(RefWin *w) {
    free(w->buf);
    free(w->raw);
    w->buf = NULL;
    w->raw = NULL;
}

static int ref_read_codes(RefWin *w, int tid, uint64_t pos, size_t len, uint8_t *dst) {
    const RefContig *e = &w->fai->e[tid];
    size_t done = 0;
    while (done < len) {
        uint64_t p = pos + done;
        if (p >= e->len) {
            memset(dst + done, 4, len - done);
            break;
        }
        uint64_t lb = e->linebases;
        uint64_t lw = e->linewidth;
        if (lb == 0) { memset(dst + done, 4, len - done); break; }
        uint64_t line = p / lb;
        uint64_t within = p % lb;
        uint64_t off;
        if (line > (UINT64_MAX - e->offset) / lw) return FR_ERR_DECODE;
        off = e->offset + line * lw + within;
        size_t chunk = (size_t)(lb - within);
        if (chunk > len - done) chunk = len - done;
        if (p + chunk > e->len) chunk = (size_t)(e->len - p);
        if (chunk > w->rawcap) {
            size_t nc = chunk * 2;
            uint8_t *nr = (uint8_t *)realloc(w->raw, nc);
            if (!nr) return FR_ERR_NOMEM;
            w->raw = nr;
            w->rawcap = nc;
        }
        ssize_t r = pread(w->fd, w->raw, chunk, (off_t)off);
        if (r != (ssize_t)chunk) return FR_ERR_DECODE;
        for (size_t i = 0; i < chunk; i++) dst[done + i] = (uint8_t)base_code_any((char)w->raw[i]);
        done += chunk;
    }
    return FR_OK;
}

static int refwin_reload(RefWin *w, int tid, uint64_t pos) {
    const RefContig *e = &w->fai->e[tid];
    if (pos >= e->len) return FR_ERR_DECODE;
    size_t want = w->hint ? w->hint : w->cap;
    if (want > w->cap) {
        uint8_t *nb = (uint8_t *)realloc(w->buf, want);
        if (!nb) return FR_ERR_NOMEM;
        w->buf = nb;
        w->cap = want;
    }
    if (pos + want > e->len) want = (size_t)(e->len - pos);
    int rc = ref_read_codes(w, tid, pos, want, w->buf);
    if (rc) return rc;
    w->tid = tid;
    w->wstart = pos;
    w->wlen = want;
    return FR_OK;
}

static inline int refwin_base(RefWin *w, int tid, uint64_t pos, int *out) {
    if (w->tid != tid || pos < w->wstart || pos >= w->wstart + w->wlen) {
        int rc = refwin_reload(w, tid, pos);
        if (rc) return rc;
    }
    *out = w->buf[pos - w->wstart];
    return FR_OK;
}

static int refwin_copy(RefWin *w, int tid, uint64_t pos, size_t len, uint8_t *dst) {
    while (len > 0) {
        if (w->tid != tid || pos < w->wstart || pos >= w->wstart + w->wlen) {
            int rc = refwin_reload(w, tid, pos);
            if (rc) return rc;
        }
        size_t avail = (size_t)(w->wstart + w->wlen - pos);
        size_t chunk = avail < len ? avail : len;
        memcpy(dst, w->buf + (pos - w->wstart), chunk);
        dst += chunk;
        pos += chunk;
        len -= chunk;
    }
    return FR_OK;
}

static int refwin_match(RefWin *w, int tid, uint64_t pos, const uint8_t *expect, size_t len) {
    while (len > 0) {
        if (w->tid != tid || pos < w->wstart || pos >= w->wstart + w->wlen) {
            int rc = refwin_reload(w, tid, pos);
            if (rc) return rc;
        }
        size_t avail = (size_t)(w->wstart + w->wlen - pos);
        size_t chunk = avail < len ? avail : len;
        if (memcmp(w->buf + (pos - w->wstart), expect, chunk) != 0) return FR_ERR_PAF;
        expect += chunk;
        pos += chunk;
        len -= chunk;
    }
    return FR_OK;
}

// ------------------------- sequence encoder -------------------------
static int enc_seq(const uint8_t *raw, size_t raw_len, const uint64_t *hdr_off, const uint32_t *hdr_lens,
                   const uint64_t *seq_off, const uint32_t *seq_lens, uint64_t n_reads, uint64_t total_bases,
                   const char *ref_path, const char *fai_path, const char *paf_path,
                   uint8_t *meta_out, size_t meta_cap, uint64_t *meta_len_out,
                   int ok_order, uint8_t *out, size_t out_cap) {
    g_last_need = 0;
    (void)total_bases;
    if (meta_len_out) *meta_len_out = 0;
    if (ok_order < 0 || ok_order > 12) return FR_ERR_INVALID;
    RefIndex idx;
    uint8_t sha[32];
    int rc = load_ref(ref_path, fai_path, &idx, sha);
    if (rc) return rc;
    rc = serialize_meta(&idx, sha, meta_out, meta_cap);
    if (rc) {
        if (rc == FR_ERR_CAP && meta_len_out) *meta_len_out = g_last_need;
        idx_free(&idx);
        return rc;
    }
    uint64_t meta_len = g_last_need;
    if (meta_len_out) *meta_len_out = meta_len;
    int ref_fd = open(ref_path, O_RDONLY);
    if (ref_fd < 0) { idx_free(&idx); return FR_ERR_IO; }
    RefWin win;
    rc = refwin_init(&win, ref_fd, &idx);
    if (rc) {
        close(ref_fd);
        idx_free(&idx);
        return rc;
    }
    SMap contig_map, read_map;
    memset(&contig_map, 0, sizeof(contig_map));
    memset(&read_map, 0, sizeof(read_map));
    rc = smap_init(&contig_map, idx.n);
    if (rc) {
        refwin_free(&win);
        close(ref_fd);
        idx_free(&idx);
        return rc;
    }
    for (size_t i = 0; i < idx.n; i++) {
        smap_put(&contig_map, idx.e[i].name, strlen(idx.e[i].name), (int)i);
    }
    rc = smap_init(&read_map, (size_t)n_reads);
    if (rc) {
        smap_free(&contig_map);
        refwin_free(&win);
        close(ref_fd);
        idx_free(&idx);
        return rc;
    }
    ReadTable rt;
    rt.raw = raw;
    rt.hdr_off = hdr_off;
    rt.hdr_lens = hdr_lens;
    rt.seq_off = seq_off;
    rt.seq_lens = seq_lens;
    rt.n_reads = n_reads;
    for (uint64_t i = 0; i < n_reads; i++) {
        const char *nm;
        size_t nl;
        read_name(&rt, i, &nm, &nl);
        if (nl == 0) { rc = FR_ERR_PAF; break; }
        if (smap_get(&read_map, nm, nl) >= 0) { rc = FR_ERR_PAF; break; }
        smap_put(&read_map, nm, nl, (int)i);
    }
    if (rc == FR_OK) {
        if ((uint64_t)hdr_off[n_reads - 1] >= raw_len) rc = FR_ERR_INVALID;
        for (uint64_t i = 0; i < n_reads; i++) {
            if ((uint64_t)seq_off[i] + (uint64_t)seq_lens[i] > raw_len) { rc = FR_ERR_INVALID; break; }
        }
    }
    AlnList *lists = NULL;
    uint64_t nlines = 0, nsec = 0, nsupp = 0;
    if (rc == FR_OK) {
        rc = parse_paf(paf_path, &rt, &idx, &read_map, &contig_map, &lists, &nlines, &nsec, &nsupp);
    }
    smap_free(&contig_map);
    smap_free(&read_map);
    if (rc) {
        refwin_free(&win);
        close(ref_fd);
        idx_free(&idx);
        return rc;
    }
    Models M;
    rc = models_init(&M, (int)idx.n, &idx, ok_order < 0 ? 12 : ok_order);
    if (rc) {
        free_aln_lists(lists, n_reads);
        refwin_free(&win);
        close(ref_fd);
        idx_free(&idx);
        return rc;
    }
    RCEnc S;
    rc_enc_init(&S, 1 << 20);
    if (!S.buf) {
        models_free(&M);
        free_aln_lists(lists, n_reads);
        refwin_free(&win);
        close(ref_fd);
        idx_free(&idx);
        return FR_ERR_NOMEM;
    }
    uint8_t *aligned = NULL;
    uint8_t *aq = NULL;
    size_t bufcap = 0;
    for (uint64_t ri = 0; ri < n_reads && rc == FR_OK; ri++) {
        const uint8_t *seq = raw + seq_off[ri];
        uint32_t L = seq_lens[ri];
        AlnList *al = &lists[ri];
        um_enc(&S, &M.len_model, L);
        int has = al->n > 0;
        rc_enc_bit(&S, &M.has_aln_prob, has);
        if (has) {
            um_enc(&S, &M.naln_model, (uint32_t)(al->n - 1));
            if (L > bufcap) {
                size_t ncap = (size_t)L + 1024;
                uint8_t *na = (uint8_t *)realloc(aligned, ncap);
                uint8_t *nq = (uint8_t *)realloc(aq, ncap);
                if (!na || !nq) {
                    if (na) aligned = na;
                    if (nq) aq = nq;
                    rc = FR_ERR_NOMEM;
                    break;
                }
                aligned = na;
                aq = nq;
                bufcap = ncap;
            }
            memset(aligned, 0, L);
            uint64_t prev_qe = 0;
            for (int k = 0; k < al->n && rc == FR_OK; k++) {
                Aln *a = &al->a[k];
                if (a->tid < 0 || (size_t)a->tid >= idx.n) { rc = FR_ERR_PAF; break; }
                uint64_t clen = idx.e[a->tid].len;
                if (M.tid_is_fm) {
                    if (fm_enc(&S, &M.tid_model, a->tid)) { rc = FR_ERR_INVALID; break; }
                } else {
                    rc_enc_direct(&S, (uint32_t)a->tid, M.tid_bits);
                }
                rc_enc_bit(&S, &M.strand_prob, a->rev);
                int bits = bits_for(clen);
                rc_enc_direct(&S, (uint32_t)a->tstart, bits);
                int64_t delta = (int64_t)a->qs - (int64_t)prev_qe;
                uint64_t zz = delta >= 0 ? (uint64_t)delta * 2 : (uint64_t)(-delta) * 2 - 1;
                um_enc(&S, &M.clip_model[0], (uint32_t)zz);
                uint32_t qlen = (uint32_t)(a->qe - a->qs);
                if (a->qs + qlen > L) { rc = FR_ERR_PAF; break; }
                for (uint32_t u = 0; u < qlen; u++) {
                    uint8_t ch = a->rev ? seq[a->qs + qlen - 1 - u] : seq[a->qs + u];
                    int b = base_code_strict(ch);
                    if (b < 0) { rc = FR_ERR_BASE; break; }
                    aq[u] = (uint8_t)(a->rev ? (3 - b) : b);
                }
                if (rc) break;
                uint32_t ne = 0;
                const char *p = a->cs;
                while (*p) {
                    if (*p == ':') {
                        p++;
                        if (*p < '0' || *p > '9') { rc = FR_ERR_PAF; break; }
                        while (*p >= '0' && *p <= '9') p++;
                    } else if (*p == '*') {
                        if (!p[1] || !p[2]) { rc = FR_ERR_PAF; break; }
                        if (ne == 0xFFFFFFFFu) { rc = FR_ERR_PAF; break; }
                        ne++;
                        p += 3;
                    } else if (*p == '+' || *p == '-') {
                        if (ne == 0xFFFFFFFFu) { rc = FR_ERR_PAF; break; }
                        ne++;
                        p++;
                        const char *s0 = p;
                        while (*p && *p != ':' && *p != '*' && *p != '+' && *p != '-') p++;
                        if (*p == '\0' && p == s0) { rc = FR_ERR_PAF; break; }
                    } else if (*p == '=') {
                        rc = FR_ERR_PAF;
                        break;
                    } else {
                        rc = FR_ERR_PAF;
                        break;
                    }
                }
                if (rc) break;
                um_enc(&S, &M.nevents_model, ne);
                p = a->cs;
                uint64_t tpos = a->tstart, qpos = 0;
                int prev_op = 3, prev_qb = 4;
                win.hint = (size_t)qlen + 2048;
                for (uint32_t ev = 0; ev < ne && rc == FR_OK; ev++) {
                    uint64_t m = 0;
                    if (*p == ':') {
                        p++;
                        if (*p < '0' || *p > '9') { rc = FR_ERR_PAF; break; }
                        while (*p >= '0' && *p <= '9') {
                            m = m * 10 + (uint64_t)(*p - '0');
                            if (m > 0xFFFFFFFFull) { rc = FR_ERR_PAF; break; }
                            p++;
                        }
                        if (rc) break;
                    }
                    if (qpos > (uint64_t)qlen || m > (uint64_t)qlen - qpos) { rc = FR_ERR_PAF; break; }
                    if (tpos > clen || m > clen - tpos) { rc = FR_ERR_PAF; break; }
                    if (m > 0) {
                        rc = refwin_match(&win, a->tid, tpos, aq + qpos, (size_t)m);
                        if (rc) break;
                    }
                    um_enc(&S, &M.match_model[prev_op], (uint32_t)m);
                    qpos += m;
                    tpos += m;
                    if (m > 0) prev_qb = aq[qpos - 1];
                    if (*p == '*') {
                        if (!p[1] || !p[2]) { rc = FR_ERR_PAF; break; }
                        int rb = base_code_cs(p[1]);
                        int qb = base_code_any(p[2]);
                        p += 3;
                        if (rb < 0 || qb > 3 || rb == qb) { rc = FR_ERR_PAF; break; }
                        if (qpos >= qlen || aq[qpos] != qb) { rc = FR_ERR_PAF; break; }
                        if (tpos >= clen) { rc = FR_ERR_PAF; break; }
                        int rbase = -1;
                        rc = refwin_base(&win, a->tid, tpos, &rbase);
                        if (rc) break;
                        if (rbase != rb) { rc = FR_ERR_PAF; break; }
                        int s = rb < 4 ? ((qb - rb - 1 + 4) & 3) : qb;
                        if (s < 0 || s >= M.mm_model[rb].n) { rc = FR_ERR_PAF; break; }
                        if (fm_enc(&S, &M.event_model[prev_op], 0)) { rc = FR_ERR_INVALID; break; }
                        if (fm_enc(&S, &M.mm_model[rb], s)) { rc = FR_ERR_INVALID; break; }
                        qpos++;
                        tpos++;
                        prev_qb = qb;
                        prev_op = 0;
                    } else if (*p == '+') {
                        p++;
                        const char *s0 = p;
                        while (*p && *p != ':' && *p != '*' && *p != '+' && *p != '-') p++;
                        uint64_t il = (uint64_t)(p - s0);
                        if (il > 0xFFFFFFFFull) { rc = FR_ERR_PAF; break; }
                        if (qpos > (uint64_t)qlen || il > (uint64_t)qlen - qpos) { rc = FR_ERR_PAF; break; }
                        for (uint64_t j = 0; j < il; j++) {
                            int qb = base_code_any(s0[j]);
                            if (qb > 3 || aq[qpos + j] != qb) { rc = FR_ERR_PAF; break; }
                        }
                        if (rc) break;
                        if (fm_enc(&S, &M.event_model[prev_op], 1)) { rc = FR_ERR_INVALID; break; }
                        um_enc(&S, &M.ins_len_model, (uint32_t)il);
                        for (uint64_t j = 0; j < il; j++) {
                            int qb = base_code_any(s0[j]);
                            if (fm_enc(&S, &M.ins_base_model[prev_qb], qb)) { rc = FR_ERR_INVALID; break; }
                            qpos++;
                            prev_qb = qb;
                        }
                        if (rc) break;
                        prev_op = 1;
                    } else if (*p == '-') {
                        p++;
                        const char *s0 = p;
                        while (*p && *p != ':' && *p != '*' && *p != '+' && *p != '-') p++;
                        uint64_t dl = (uint64_t)(p - s0);
                        if (dl > 0xFFFFFFFFull) { rc = FR_ERR_PAF; break; }
                        if (tpos > clen || dl > clen - tpos) { rc = FR_ERR_PAF; break; }
                        if (fm_enc(&S, &M.event_model[prev_op], 2)) { rc = FR_ERR_INVALID; break; }
                        um_enc(&S, &M.del_len_model, (uint32_t)dl);
                        tpos += dl;
                        prev_op = 2;
                    } else {
                        rc = FR_ERR_PAF;
                        break;
                    }
                }
                if (rc) break;
                uint64_t m = 0;
                if (*p == ':') {
                    p++;
                    if (*p < '0' || *p > '9') { rc = FR_ERR_PAF; break; }
                    while (*p >= '0' && *p <= '9') {
                        m = m * 10 + (uint64_t)(*p - '0');
                        if (m > 0xFFFFFFFFull) { rc = FR_ERR_PAF; break; }
                        p++;
                    }
                    if (rc) break;
                }
                if (*p != 0) { rc = FR_ERR_PAF; break; }
                if (qpos > (uint64_t)qlen || m > (uint64_t)qlen - qpos) { rc = FR_ERR_PAF; break; }
                if (tpos > clen || m > clen - tpos) { rc = FR_ERR_PAF; break; }
                if (m > 0) {
                    rc = refwin_match(&win, a->tid, tpos, aq + qpos, (size_t)m);
                    if (rc) break;
                }
                um_enc(&S, &M.match_model[prev_op], (uint32_t)m);
                qpos += m;
                tpos += m;
                if (qpos != qlen) { rc = FR_ERR_PAF; break; }
                if (tpos != a->tend) { rc = FR_ERR_PAF; break; }
                if ((uint64_t)a->qs + qlen > L) { rc = FR_ERR_PAF; break; }
                for (uint32_t i = 0; i < qlen; i++) aligned[a->qs + i] = 1;
                if (a->qe > prev_qe) prev_qe = a->qe;
            }
            if (rc) break;
            uint64_t suffix = (uint64_t)L - prev_qe;
            um_enc(&S, &M.clip_model[1], (uint32_t)suffix);
            uint64_t hist = 0;
            for (uint32_t i = 0; i < L; i++) {
                int b = base_code_strict(seq[i]);
                if (b < 0) { rc = FR_ERR_BASE; break; }
                if (!aligned[i]) ok_enc(&S, &M.ok, &hist, b);
                else { hist = (hist << 2) | (uint64_t)b; }
            }
        } else {
            uint64_t hist = 0;
            for (uint32_t i = 0; i < L; i++) {
                int b = base_code_strict(seq[i]);
                if (b < 0) { rc = FR_ERR_BASE; break; }
                ok_enc(&S, &M.ok, &hist, b);
            }
        }
    }
    if (rc == FR_OK) {
        rc_enc_flush(&S);
        if (S.len > out_cap) {
            g_last_need = (uint64_t)S.len;
            rc = FR_ERR_CAP;
        } else {
            memcpy(out, S.buf, S.len);
            rc = (int)S.len;
        }
    }
    free(aligned);
    free(aq);
    free(S.buf);
    models_free(&M);
    free_aln_lists(lists, n_reads);
    refwin_free(&win);
    close(ref_fd);
    idx_free(&idx);
    return rc;
}

int64_t fqz_ref_enc_seq(const uint8_t *raw, size_t raw_len,
                        const uint64_t *hdr_off, size_t hdr_off_len,
                        const uint32_t *hdr_lens, size_t hdr_lens_len,
                        const uint64_t *seq_off, size_t seq_off_len,
                        const uint32_t *seq_lens, size_t seq_lens_len,
                        uint64_t n_reads, uint64_t total_bases,
                        const char *ref_path, const char *fai_path, const char *paf_path,
                        uint8_t *meta_out, size_t meta_cap, uint64_t *meta_len_out,
                        int64_t ok_order,
                        uint8_t *out, size_t out_cap) {
    if (!raw || !hdr_off || !hdr_lens || !seq_off || !seq_lens || !ref_path || !ref_path[0] ||
        !fai_path || !paf_path || !meta_out || !meta_len_out || !out || n_reads == 0) return FR_ERR_INVALID;
    if (hdr_off_len < n_reads || hdr_lens_len < n_reads || seq_off_len < n_reads || seq_lens_len < n_reads) return FR_ERR_INVALID;
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n_reads; i++) {
        if (seq_lens[i] > UINT64_MAX - sum) return FR_ERR_INVALID;
        sum += seq_lens[i];
    }
    if (sum != total_bases) return FR_ERR_INVALID;
    int ok = ok_order <= 0 ? 12 : (int)ok_order;
    if (ok > 12) return FR_ERR_INVALID;
    return enc_seq(raw, raw_len, hdr_off, hdr_lens, seq_off, seq_lens, n_reads, total_bases,
                   ref_path, fai_path, paf_path, meta_out, meta_cap, meta_len_out, ok, out, out_cap);
}

// ------------------------- sequence decoder -------------------------
static int dec_seq(const uint8_t *sec, size_t sec_len, const RefIndex *fai, int ok_order, uint64_t n_reads,
                   uint64_t *lens_out, uint8_t *seq_out, uint64_t total_bases, int ref_fd) {
    RCDec d;
    rc_dec_init(&d, sec, sec_len);
    Models M;
    int rc = models_init(&M, (int)fai->n, fai, ok_order);
    if (rc) return rc;
    RefWin win;
    rc = refwin_init(&win, ref_fd, fai);
    if (rc) { models_free(&M); return rc; }
    uint8_t *buf = NULL;
    uint8_t *known = NULL;
    uint8_t *aq = NULL;
    size_t bufcap = 0;
    uint64_t off = 0;
    for (uint64_t ri = 0; ri < n_reads && rc == FR_OK; ri++) {
        uint32_t L = um_dec(&d, &M.len_model);
        lens_out[ri] = L;
        if (L == 0 || (uint64_t)L > total_bases - off) { rc = FR_ERR_DECODE; break; }
        if (L > bufcap) {
            size_t ncap = (size_t)L + 1024;
            uint8_t *nb = (uint8_t *)realloc(buf, ncap);
            uint8_t *nk = (uint8_t *)realloc(known, ncap);
            uint8_t *nq = (uint8_t *)realloc(aq, ncap);
            if (!nb || !nk || !nq) {
                if (nb) buf = nb;
                if (nk) known = nk;
                if (nq) aq = nq;
                rc = FR_ERR_NOMEM;
                break;
            }
            buf = nb;
            known = nk;
            aq = nq;
            bufcap = ncap;
        }
        win.hint = (size_t)L + 2048;
        int has = rc_dec_bit(&d, &M.has_aln_prob);
        if (has) {
            memset(known, 0, L);
            uint32_t naln = um_dec(&d, &M.naln_model) + 1;
            if (naln > 1000000u || (uint64_t)naln > (uint64_t)L * 4 + 16) { rc = FR_ERR_DECODE; break; }
            uint64_t prev_qe = 0;
            for (uint32_t k = 0; k < naln && rc == FR_OK; k++) {
                int tid = M.tid_is_fm ? fm_dec(&d, &M.tid_model) : (int)rc_dec_direct(&d, M.tid_bits);
                if (tid < 0 || (size_t)tid >= fai->n) { rc = FR_ERR_DECODE; break; }
                uint64_t clen = fai->e[tid].len;
                int rev = rc_dec_bit(&d, &M.strand_prob);
                int bits = bits_for(clen);
                uint64_t tstart = rc_dec_direct(&d, bits);
                if (tstart >= clen) { rc = FR_ERR_DECODE; break; }
                uint64_t zz = um_dec(&d, &M.clip_model[0]);
                int64_t delta = (zz & 1) ? -(int64_t)((zz + 1) >> 1) : (int64_t)(zz >> 1);
                int64_t qs_s = (int64_t)prev_qe + delta;
                if (qs_s < 0 || (uint64_t)qs_s >= (uint64_t)L) { rc = FR_ERR_DECODE; break; }
                uint64_t qs = (uint64_t)qs_s;
                uint32_t ne = um_dec(&d, &M.nevents_model);
                if ((uint64_t)ne > (uint64_t)L * 8 + 1024) { rc = FR_ERR_DECODE; break; }
                uint64_t tpos = tstart, qpos = 0;
                int prev_op = 3, prev_qb = 4;
                for (uint32_t ev = 0; ev < ne && rc == FR_OK; ev++) {
                    uint32_t m = um_dec(&d, &M.match_model[prev_op]);
                    if (qpos + m > L) { rc = FR_ERR_DECODE; break; }
                    if (tpos + m > clen) { rc = FR_ERR_DECODE; break; }
                    rc = refwin_copy(&win, tid, tpos, m, aq + qpos);
                    if (rc) break;
                    if (m > 0) prev_qb = aq[qpos + m - 1];
                    qpos += m;
                    tpos += m;
                    int et = fm_dec(&d, &M.event_model[prev_op]);
                    if (et == 0) {
                        int rb;
                        rc = refwin_base(&win, tid, tpos, &rb);
                        if (rc) break;
                        int s = fm_dec(&d, &M.mm_model[rb]);
                        int qb = rb < 4 ? ((rb + 1 + s) & 3) : s;
                        if (qpos >= L || tpos >= clen) { rc = FR_ERR_DECODE; break; }
                        aq[qpos++] = (uint8_t)qb;
                        tpos++;
                        prev_qb = qb;
                        prev_op = 0;
                    } else if (et == 1) {
                        uint32_t il = um_dec(&d, &M.ins_len_model);
                        if (qpos + il > L) { rc = FR_ERR_DECODE; break; }
                        for (uint32_t j = 0; j < il; j++) {
                            int qb = fm_dec(&d, &M.ins_base_model[prev_qb]);
                            aq[qpos++] = (uint8_t)qb;
                            prev_qb = qb;
                        }
                        prev_op = 1;
                    } else if (et == 2) {
                        uint32_t dl = um_dec(&d, &M.del_len_model);
                        if ((uint64_t)dl > clen - tpos) { rc = FR_ERR_DECODE; break; }
                        tpos += dl;
                        prev_op = 2;
                    } else {
                        rc = FR_ERR_DECODE;
                        break;
                    }
                }
                if (rc) break;
                uint32_t m = um_dec(&d, &M.match_model[prev_op]);
                if (qpos + m > L) { rc = FR_ERR_DECODE; break; }
                if (tpos + m > clen) { rc = FR_ERR_DECODE; break; }
                rc = refwin_copy(&win, tid, tpos, m, aq + qpos);
                if (rc) break;
                qpos += m;
                tpos += m;
                if (qpos == 0 || qs + qpos > L) { rc = FR_ERR_DECODE; break; }
                if (!rev) {
                    for (uint64_t i = 0; i < qpos; i++) buf[qs + i] = aq[i];
                } else {
                    for (uint64_t i = 0; i < qpos; i++) buf[qs + i] = (uint8_t)(3 - aq[qpos - 1 - i]);
                }
                for (uint64_t i = 0; i < qpos; i++) known[qs + i] = 1;
                if (qs + qpos > prev_qe) prev_qe = qs + qpos;
            }
            if (rc) break;
            uint64_t suffix = um_dec(&d, &M.clip_model[1]);
            if (suffix > L || prev_qe + suffix != L) { rc = FR_ERR_DECODE; break; }
            uint64_t hist = 0;
            for (uint32_t i = 0; i < L; i++) {
                int b;
                if (!known[i]) {
                    b = ok_dec(&d, &M.ok, &hist);
                    buf[i] = (uint8_t)b;
                } else {
                    b = buf[i];
                    hist = (hist << 2) | (uint64_t)b;
                }
            }
        } else {
            uint64_t hist = 0;
            for (uint32_t i = 0; i < L; i++) buf[i] = (uint8_t)ok_dec(&d, &M.ok, &hist);
        }
        for (uint32_t i = 0; i < L; i++) {
            if (buf[i] > 3) { rc = FR_ERR_DECODE; break; }
            seq_out[off + i] = (uint8_t)BASECH[buf[i]];
        }
        if (rc) break;
        off += L;
    }
    if (rc == FR_OK && off != total_bases) rc = FR_ERR_DECODE;
    if (rc == FR_OK && d.pos > sec_len) rc = FR_ERR_DECODE;
    free(buf);
    free(known);
    free(aq);
    refwin_free(&win);
    models_free(&M);
    return rc;
}

int64_t fqz_ref_dec_seq(const uint8_t *sec, size_t sec_len, const char *ref_path, const char *fai_path,
                        const uint8_t *meta, size_t meta_len, uint64_t n_reads, uint64_t total_bases,
                        int64_t ok_order, uint64_t *lens_out, size_t lens_out_len,
                        uint8_t *seq_out, size_t seq_cap) {
    if (!sec || !ref_path || !meta || !lens_out || !seq_out || n_reads == 0) return FR_ERR_INVALID;
    if (lens_out_len < n_reads) return FR_ERR_INVALID;
    if (seq_cap < total_bases) return FR_ERR_CAP;
    int ok = ok_order <= 0 ? 12 : (int)ok_order;
    if (ok > 12) return FR_ERR_INVALID;
    RefIndex ordered;
    int ref_fd = -1;
    int rc = resolve_ref(ref_path, fai_path, meta, meta_len, &ordered, &ref_fd);
    if (rc) return rc;
    rc = dec_seq(sec, sec_len, &ordered, ok, n_reads, lens_out, seq_out, total_bases, ref_fd);
    if (ref_fd >= 0) close(ref_fd);
    idx_free(&ordered);
    return rc;
}
