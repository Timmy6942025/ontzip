#include "cram_gzip.h"
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* CRC-32                                                             */
/* ------------------------------------------------------------------ */

static uint32_t crc_table[8][256];
static int crc_ready = 0;

static void crc_init(void) {
    if (crc_ready) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        crc_table[0][i] = c;
    }
    for (int t = 1; t < 8; t++) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = crc_table[t - 1][i];
            crc_table[t][i] = crc_table[0][c & 0xFFu] ^ (c >> 8);
        }
    }
    crc_ready = 1;
}

uint32_t cram_crc32(uint32_t crc, const uint8_t *data, size_t len) {
    crc_init();
    uint32_t c = crc ^ 0xFFFFFFFFu;
    while (len >= 8) {
        uint32_t lo = (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
                      ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
        uint32_t hi = (uint32_t)data[4] | ((uint32_t)data[5] << 8) |
                      ((uint32_t)data[6] << 16) | ((uint32_t)data[7] << 24);
        lo ^= c;
        c = crc_table[7][lo & 0xFFu] ^
            crc_table[6][(lo >> 8) & 0xFFu] ^
            crc_table[5][(lo >> 16) & 0xFFu] ^
            crc_table[4][(lo >> 24) & 0xFFu] ^
            crc_table[3][hi & 0xFFu] ^
            crc_table[2][(hi >> 8) & 0xFFu] ^
            crc_table[1][(hi >> 16) & 0xFFu] ^
            crc_table[0][(hi >> 24) & 0xFFu];
        data += 8;
        len -= 8;
    }
    while (len--) c = crc_table[0][(c ^ *data++) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

/* ------------------------------------------------------------------ */
/* RFC 1951 / 1952 gzip inflater (adapted from src/bed/gz_ffi.c)      */
/* ------------------------------------------------------------------ */

typedef struct {
    const uint8_t *in;
    size_t len;
    size_t pos;
    uint32_t buf;
    int bits;
} BitReader;

static int br_fill(BitReader *br, int n) {
    while (br->bits < n) {
        if (br->pos >= br->len) return 0;
        br->buf |= (uint32_t)br->in[br->pos++] << br->bits;
        br->bits += 8;
    }
    return 1;
}

static int br_get(BitReader *br, int n, uint32_t *out) {
    if (n == 0) {
        *out = 0;
        return 1;
    }
    if (!br_fill(br, n)) return 0;
    *out = br->buf & ((1u << n) - 1u);
    br->buf >>= n;
    br->bits -= n;
    return 1;
}

static int br_peek(BitReader *br, int n, uint32_t *out) {
    if (!br_fill(br, n)) return 0;
    *out = br->buf & ((1u << n) - 1u);
    return 1;
}

static void br_drop(BitReader *br, int n) {
    br->buf >>= n;
    br->bits -= n;
}

static void br_align(BitReader *br) {
    int discard = br->bits & 7;
    br->buf >>= discard;
    br->bits -= discard;
    int rewind = br->bits >> 3;
    br->pos -= (size_t)rewind;
    br->buf = 0;
    br->bits = 0;
}

#define MAX_BITS 15
#define FAST_BITS 9
#define FAST_SIZE (1 << FAST_BITS)
#define MAX_SYMS 288

typedef struct {
    uint16_t fast[FAST_SIZE];
    uint16_t count[MAX_BITS + 1];
    uint16_t first_code[MAX_BITS + 1];
    uint16_t first_sym[MAX_BITS + 1];
    uint16_t symbols[MAX_SYMS];
} Huff;

static uint32_t reverse_bits(uint32_t code, int len) {
    uint32_t r = 0;
    for (int i = 0; i < len; i++) {
        r = (r << 1) | (code & 1u);
        code >>= 1;
    }
    return r;
}

static int huff_build(Huff *h, const uint8_t *lengths, int n) {
    memset(h, 0, sizeof(*h));
    if (n > MAX_SYMS) return 0;
    for (int i = 0; i < n; i++) {
        int l = lengths[i];
        if (l > MAX_BITS) return 0;
        if (l > 0) h->count[l]++;
    }
    int left = 1;
    for (int l = 1; l <= MAX_BITS; l++) {
        left <<= 1;
        left -= h->count[l];
        if (left < 0) return 0;
    }
    uint32_t code = 0;
    int idx = 0;
    for (int l = 1; l <= MAX_BITS; l++) {
        h->first_code[l] = (uint16_t)code;
        h->first_sym[l] = (uint16_t)idx;
        code = (code + h->count[l]) << 1;
        idx += h->count[l];
    }
    idx = 0;
    for (int l = 1; l <= MAX_BITS; l++) {
        for (int s = 0; s < n; s++) {
            if (lengths[s] == l) h->symbols[idx++] = (uint16_t)s;
        }
    }
    uint32_t next_code[MAX_BITS + 1];
    for (int l = 1; l <= MAX_BITS; l++) next_code[l] = h->first_code[l];
    for (int i = 0; i < idx; i++) {
        int s = h->symbols[i];
        int l = lengths[s];
        uint32_t c = next_code[l]++;
        if (l <= FAST_BITS) {
            uint32_t rev = reverse_bits(c, l);
            uint16_t entry = (uint16_t)((l << 9) | s);
            uint32_t step = 1u << l;
            for (uint32_t j = rev; j < FAST_SIZE; j += step) h->fast[j] = entry;
        }
    }
    return 1;
}

static int huff_decode(Huff *h, BitReader *br) {
    uint32_t peek;
    if (!br_peek(br, FAST_BITS, &peek)) return -1;
    uint16_t e = h->fast[peek];
    if (e != 0) {
        int l = e >> 9;
        br_drop(br, l);
        return e & 0x1FF;
    }
    uint32_t code = 0;
    for (int l = 1; l <= MAX_BITS; l++) {
        uint32_t bit;
        if (!br_get(br, 1, &bit)) return -1;
        code = (code << 1) | bit;
        uint32_t cnt = h->count[l];
        if (cnt != 0 && code >= h->first_code[l] && code - h->first_code[l] < cnt) {
            return h->symbols[h->first_sym[l] + (code - h->first_code[l])];
        }
    }
    return -1;
}

typedef struct {
    uint8_t *dst;
    size_t cap;
    uint64_t total;
    uint64_t member_out;
    uint32_t crc;
    uint8_t window[32768];
    uint32_t wpos;
} Out;

static void out_byte(Out *o, uint8_t b) {
    if (o->dst != NULL && o->total < (uint64_t)o->cap) {
        o->dst[o->total] = b;
    }
    o->total++;
    o->member_out++;
    o->window[o->wpos & 32767u] = b;
    o->wpos++;
    o->crc = crc_table[0][(o->crc ^ b) & 0xFFu] ^ (o->crc >> 8);
}

static int out_copy(Out *o, uint32_t dist, uint32_t len) {
    if (dist == 0 || (uint64_t)dist > o->member_out) return 0;
    for (uint32_t i = 0; i < len; i++) {
        uint8_t b = o->window[(o->wpos - dist) & 32767u];
        out_byte(o, b);
    }
    return 1;
}

static const uint16_t LEN_BASE[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const uint8_t LEN_EXTRA[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};
static const uint16_t DIST_BASE[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
};
static const uint8_t DIST_EXTRA[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};

static void build_fixed(Huff *lit, Huff *dist) {
    uint8_t ll[288];
    for (int i = 0; i <= 143; i++) ll[i] = 8;
    for (int i = 144; i <= 255; i++) ll[i] = 9;
    for (int i = 256; i <= 279; i++) ll[i] = 7;
    for (int i = 280; i <= 287; i++) ll[i] = 8;
    huff_build(lit, ll, 288);
    uint8_t dl[32];
    for (int i = 0; i < 32; i++) dl[i] = 5;
    huff_build(dist, dl, 32);
}

static int inflate_block(BitReader *br, Out *o, const Huff *fixed_lit, const Huff *fixed_dist) {
    uint32_t bfinal, btype;
    if (!br_get(br, 1, &bfinal)) return 0;
    if (!br_get(br, 2, &btype)) return 0;
    if (btype == 0) {
        br_align(br);
        if (br->pos + 4 > br->len) return 0;
        uint32_t len = (uint32_t)br->in[br->pos] | ((uint32_t)br->in[br->pos + 1] << 8);
        uint32_t nlen = (uint32_t)br->in[br->pos + 2] | ((uint32_t)br->in[br->pos + 3] << 8);
        br->pos += 4;
        if ((len ^ 0xFFFFu) != nlen) return 0;
        if (br->pos + len > br->len) return 0;
        for (uint32_t i = 0; i < len; i++) out_byte(o, br->in[br->pos++]);
        return bfinal ? 2 : 1;
    }
    Huff dyn_lit, dyn_dist;
    Huff *lit = (Huff *)fixed_lit;
    Huff *dist = (Huff *)fixed_dist;
    if (btype == 2) {
        uint32_t hlit, hdist, hclen;
        if (!br_get(br, 5, &hlit)) return 0;
        if (!br_get(br, 5, &hdist)) return 0;
        if (!br_get(br, 4, &hclen)) return 0;
        int nlit = (int)hlit + 257;
        int ndist = (int)hdist + 1;
        int nclen = (int)hclen + 4;
        if (nlit > 286 || ndist > 30) return 0;
        static const uint8_t CL_ORDER[19] = {
            16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
        };
        uint8_t cl_lengths[19];
        memset(cl_lengths, 0, sizeof(cl_lengths));
        for (int i = 0; i < nclen; i++) {
            uint32_t v;
            if (!br_get(br, 3, &v)) return 0;
            cl_lengths[CL_ORDER[i]] = (uint8_t)v;
        }
        Huff cl_huff;
        if (!huff_build(&cl_huff, cl_lengths, 19)) return 0;
        uint8_t lengths[286 + 30];
        memset(lengths, 0, sizeof(lengths));
        int total = nlit + ndist;
        int i = 0;
        while (i < total) {
            int sym = huff_decode(&cl_huff, br);
            if (sym < 0) return 0;
            if (sym < 16) {
                lengths[i++] = (uint8_t)sym;
            } else if (sym == 16) {
                if (i == 0) return 0;
                uint32_t rep;
                if (!br_get(br, 2, &rep)) return 0;
                rep += 3;
                uint8_t prev = lengths[i - 1];
                if (i + (int)rep > total) return 0;
                while (rep--) lengths[i++] = prev;
            } else if (sym == 17) {
                uint32_t rep;
                if (!br_get(br, 3, &rep)) return 0;
                rep += 3;
                if (i + (int)rep > total) return 0;
                while (rep--) lengths[i++] = 0;
            } else if (sym == 18) {
                uint32_t rep;
                if (!br_get(br, 7, &rep)) return 0;
                rep += 11;
                if (i + (int)rep > total) return 0;
                while (rep--) lengths[i++] = 0;
            } else {
                return 0;
            }
        }
        if (!huff_build(&dyn_lit, lengths, nlit)) return 0;
        if (!huff_build(&dyn_dist, lengths + nlit, ndist)) return 0;
        lit = &dyn_lit;
        dist = &dyn_dist;
    } else if (btype != 1) {
        return 0;
    }
    for (;;) {
        int sym = huff_decode(lit, br);
        if (sym < 0) return 0;
        if (sym < 256) {
            out_byte(o, (uint8_t)sym);
        } else if (sym == 256) {
            break;
        } else if (sym <= 285) {
            int lc = sym - 257;
            uint32_t extra = 0;
            if (LEN_EXTRA[lc] != 0 && !br_get(br, LEN_EXTRA[lc], &extra)) return 0;
            uint32_t len = (uint32_t)LEN_BASE[lc] + extra;
            int dsym = huff_decode(dist, br);
            if (dsym < 0 || dsym > 29) return 0;
            uint32_t dextra = 0;
            if (DIST_EXTRA[dsym] != 0 && !br_get(br, DIST_EXTRA[dsym], &dextra)) return 0;
            uint32_t d = (uint32_t)DIST_BASE[dsym] + dextra;
            if (!out_copy(o, d, len)) return 0;
        } else {
            return 0;
        }
    }
    return bfinal ? 2 : 1;
}

static int parse_gzip_header(const uint8_t *src, size_t n, size_t *pos) {
    size_t start = *pos;
    size_t p = start;
    if (p + 10 > n) return 0;
    if (src[p] != 0x1f || src[p + 1] != 0x8b) return 0;
    if (src[p + 2] != 8) return 0;
    uint8_t flg = src[p + 3];
    if ((flg & 0xE0u) != 0) return 0;
    p += 10;
    if ((flg & 0x04u) != 0) {
        if (p + 2 > n) return 0;
        uint32_t xlen = (uint32_t)src[p] | ((uint32_t)src[p + 1] << 8);
        p += 2;
        if (p + xlen > n) return 0;
        p += xlen;
    }
    if ((flg & 0x08u) != 0) {
        while (p < n && src[p] != 0) p++;
        if (p >= n) return 0;
        p++;
    }
    if ((flg & 0x10u) != 0) {
        while (p < n && src[p] != 0) p++;
        if (p >= n) return 0;
        p++;
    }
    if ((flg & 0x02u) != 0) {
        if (p + 2 > n) return 0;
        uint32_t crc = 0xFFFFFFFFu;
        for (size_t i = start; i < p; i++) {
            crc = crc_table[0][(crc ^ src[i]) & 0xFFu] ^ (crc >> 8);
        }
        crc ^= 0xFFFFFFFFu;
        uint32_t stored = (uint32_t)src[p] | ((uint32_t)src[p + 1] << 8);
        if ((crc & 0xFFFFu) != stored) return 0;
        p += 2;
    }
    *pos = p;
    return 1;
}

int64_t cram_gzip_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    if (!src || n == 0) return -1;
    crc_init();
    Huff fixed_lit, fixed_dist;
    build_fixed(&fixed_lit, &fixed_dist);
    Out o;
    memset(&o, 0, sizeof(o));
    o.dst = dst;
    o.cap = cap;
    size_t pos = 0;
    int members = 0;
    while (pos < n) {
        if (!parse_gzip_header(src, n, &pos)) return -1;
        o.member_out = 0;
        o.wpos = 0;
        o.crc = 0xFFFFFFFFu;
        BitReader br;
        br.in = src;
        br.len = n;
        br.pos = pos;
        br.buf = 0;
        br.bits = 0;
        int done = 0;
        while (!done) {
            int r = inflate_block(&br, &o, &fixed_lit, &fixed_dist);
            if (r == 0) return -1;
            if (r == 2) done = 1;
        }
        br_align(&br);
        pos = br.pos;
        if (pos + 8 > n) return -1;
        uint32_t stored_crc = (uint32_t)src[pos]
            | ((uint32_t)src[pos + 1] << 8)
            | ((uint32_t)src[pos + 2] << 16)
            | ((uint32_t)src[pos + 3] << 24);
        uint32_t stored_isize = (uint32_t)src[pos + 4]
            | ((uint32_t)src[pos + 5] << 8)
            | ((uint32_t)src[pos + 6] << 16)
            | ((uint32_t)src[pos + 7] << 24);
        pos += 8;
        uint32_t crc = o.crc ^ 0xFFFFFFFFu;
        if (crc != stored_crc) return -1;
        if ((uint32_t)(o.member_out & 0xFFFFFFFFu) != stored_isize) return -1;
        members++;
        if (o.total > 0x7FFFFFFFFFFFFFFFULL) return -1;
    }
    if (members == 0) return -1;
    if (dst == NULL || o.total > (uint64_t)cap) return -(int64_t)o.total;
    return (int64_t)o.total;
}

/* ------------------------------------------------------------------ */
/* Self-contained gzip encoder (fixed-Huffman DEFLATE + LZ77)         */
/* ------------------------------------------------------------------ */

typedef struct {
    uint8_t *buf;
    size_t len;
    size_t cap;
    uint32_t bitbuf;
    int bitcnt;
    int err;
} BitOut;

static int bo_reserve(BitOut *b, size_t need) {
    if (b->len + need <= b->cap) return 0;
    size_t nc = b->cap ? b->cap : 1024;
    while (nc < b->len + need) nc = nc + (nc >> 1) + 256;
    uint8_t *p = (uint8_t *)realloc(b->buf, nc);
    if (!p) { b->err = 1; return -1; }
    b->buf = p;
    b->cap = nc;
    return 0;
}

static void bo_put(BitOut *b, uint32_t bits, int n) {
    if (b->err) return;
    b->bitbuf |= (bits & ((n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1u))) << b->bitcnt;
    b->bitcnt += n;
    while (b->bitcnt >= 8) {
        if (bo_reserve(b, 1) < 0) return;
        b->buf[b->len++] = (uint8_t)(b->bitbuf & 0xFFu);
        b->bitbuf >>= 8;
        b->bitcnt -= 8;
    }
}

static void bo_flush(BitOut *b) {
    if (b->err) return;
    if (b->bitcnt > 0) {
        if (bo_reserve(b, 1) < 0) return;
        b->buf[b->len++] = (uint8_t)(b->bitbuf & 0xFFu);
        b->bitbuf = 0;
        b->bitcnt = 0;
    }
}

static void emit_fixed_lit(BitOut *b, int sym) {
    uint32_t code;
    int len;
    if (sym <= 143) { code = 0x30u + (uint32_t)sym; len = 8; }
    else if (sym <= 255) { code = 0x190u + (uint32_t)(sym - 144); len = 9; }
    else if (sym <= 279) { code = (uint32_t)(sym - 256); len = 7; }
    else { code = 0xC0u + (uint32_t)(sym - 280); len = 8; }
    bo_put(b, reverse_bits(code, len), len);
}

static void emit_fixed_dist(BitOut *b, int sym) {
    bo_put(b, reverse_bits((uint32_t)sym, 5), 5);
}

static void emit_match(BitOut *b, int len, int dist) {
    int lc = 28;
    while (lc > 0 && len < (int)LEN_BASE[lc]) lc--;
    emit_fixed_lit(b, 257 + lc);
    if (LEN_EXTRA[lc]) bo_put(b, (uint32_t)(len - LEN_BASE[lc]), LEN_EXTRA[lc]);
    int dc = 29;
    while (dc > 0 && dist < (int)DIST_BASE[dc]) dc--;
    emit_fixed_dist(b, dc);
    if (DIST_EXTRA[dc]) bo_put(b, (uint32_t)(dist - DIST_BASE[dc]), DIST_EXTRA[dc]);
}

/* ------------------------------------------------------------------ */
/* Dynamic-Huffman DEFLATE encoder with lazy LZ77                     */
/* ------------------------------------------------------------------ */

#define GZ_HASH_BITS 15
#define GZ_HASH_SIZE (1 << GZ_HASH_BITS)
#define GZ_WIN 32768
#define GZ_MAX_MATCH 258
#define GZ_CHUNK_BYTES (4u << 20)
#define GZ_CHUNK_TOKS (1u << 20)

typedef struct {
    uint16_t len;   /* literal byte when dist == 0, else match length */
    uint16_t dist;  /* 0 = literal, 1..32768 = match distance */
} GzTok;

typedef struct {
    GzTok *toks;
    size_t ntoks, cap;
    size_t chunk_start, chunk_end;
} GzChunk;

static int gz_tok_push(GzChunk *c, uint16_t len, uint16_t dist) {
    if (c->ntoks == c->cap) {
        size_t nc = c->cap ? c->cap * 2 : 4096;
        GzTok *p = (GzTok *)realloc(c->toks, nc * sizeof(GzTok));
        if (!p) return -1;
        c->toks = p;
        c->cap = nc;
    }
    c->toks[c->ntoks].len = len;
    c->toks[c->ntoks].dist = dist;
    c->ntoks++;
    return 0;
}

static int gz_len_code(int len) {
    int lc = 28;
    while (lc > 0 && len < (int)LEN_BASE[lc]) lc--;
    return lc;
}

static int gz_dist_code(int dist) {
    int dc = 29;
    while (dc > 0 && dist < (int)DIST_BASE[dc]) dc--;
    return dc;
}

static int gz_fixed_lit_len(int sym) {
    if (sym <= 143) return 8;
    if (sym <= 255) return 9;
    if (sym <= 279) return 7;
    return 8;
}

static void gz_build_lengths(const uint32_t *freq, int n, int max_bits, uint8_t *lens) {
    memset(lens, 0, (size_t)n);
    int nz = 0;
    for (int i = 0; i < n; i++) if (freq[i]) nz++;
    if (nz == 0) return;
    if (nz == 1) {
        for (int i = 0; i < n; i++) if (freq[i]) { lens[i] = 1; break; }
        return;
    }
    uint32_t f[286];
    for (int i = 0; i < n; i++) f[i] = freq[i];
    for (;;) {
        int sym[572];
        uint64_t weight[572];
        int parent[572];
        int m = 0;
        for (int i = 0; i < n; i++) {
            if (f[i]) { sym[m] = i; weight[m] = f[i]; parent[m] = -1; m++; }
        }
        int nodes = m;
        int active = m;
        while (active > 1) {
            int a = -1, b = -1;
            for (int k = 0; k < nodes; k++) {
                if (parent[k] != -1) continue;
                if (a < 0 || weight[k] < weight[a]) { b = a; a = k; }
                else if (b < 0 || weight[k] < weight[b]) { b = k; }
            }
            sym[nodes] = -1;
            weight[nodes] = weight[a] + weight[b];
            parent[nodes] = -1;
            parent[a] = nodes;
            parent[b] = nodes;
            nodes++;
            active--;
        }
        int maxd = 0;
        for (int k = 0; k < m; k++) {
            int d = 0;
            int p = k;
            while (parent[p] != -1) { p = parent[p]; d++; }
            lens[sym[k]] = (uint8_t)d;
            if (d > maxd) maxd = d;
        }
        if (maxd <= max_bits) break;
        for (int i = 0; i < n; i++) if (f[i]) f[i] = (f[i] + 1) >> 1;
    }
}

static void gz_build_codes(const uint8_t *lens, int n, uint16_t *codes) {
    uint16_t bl_count[16];
    memset(bl_count, 0, sizeof(bl_count));
    for (int i = 0; i < n; i++) if (lens[i]) bl_count[lens[i]]++;
    uint16_t next_code[16];
    uint16_t code = 0;
    for (int bits = 1; bits <= 15; bits++) {
        code = (uint16_t)((code + bl_count[bits - 1]) << 1);
        next_code[bits] = code;
    }
    for (int i = 0; i < n; i++) {
        if (lens[i]) codes[i] = (uint16_t)reverse_bits(next_code[lens[i]]++, lens[i]);
        else codes[i] = 0;
    }
}

static const uint8_t GZ_CL_ORDER[19] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

typedef struct {
    uint8_t sym;
    uint8_t ebits;
    uint8_t eval;
} ClTok;

static int gz_rle_lengths(const uint8_t *all, int total, ClTok *out, int max_out, uint32_t *cl_freq) {
    int n = 0;
    int i = 0;
    while (i < total) {
        int len = all[i];
        int run = 1;
        while (i + run < total && all[i + run] == len) run++;
        if (len == 0) {
            while (run >= 11) {
                int r = run > 138 ? 138 : run;
                if (n >= max_out) return -1;
                out[n].sym = 18; out[n].ebits = 7; out[n].eval = (uint8_t)(r - 11);
                cl_freq[18]++; n++;
                i += r; run -= r;
            }
            if (run >= 3) {
                if (n >= max_out) return -1;
                out[n].sym = 17; out[n].ebits = 3; out[n].eval = (uint8_t)(run - 3);
                cl_freq[17]++; n++;
                i += run; run = 0;
            }
            while (run-- > 0) {
                if (n >= max_out) return -1;
                out[n].sym = 0; out[n].ebits = 0; out[n].eval = 0;
                cl_freq[0]++; n++;
                i++;
            }
        } else {
            if (n >= max_out) return -1;
            out[n].sym = (uint8_t)len; out[n].ebits = 0; out[n].eval = 0;
            cl_freq[len]++; n++;
            i++; run--;
            while (run >= 3) {
                int r = run > 6 ? 6 : run;
                if (n >= max_out) return -1;
                out[n].sym = 16; out[n].ebits = 2; out[n].eval = (uint8_t)(r - 3);
                cl_freq[16]++; n++;
                i += r; run -= r;
            }
            while (run-- > 0) {
                if (n >= max_out) return -1;
                out[n].sym = (uint8_t)len; out[n].ebits = 0; out[n].eval = 0;
                cl_freq[len]++; n++;
                i++;
            }
        }
    }
    return n;
}

static void gz_emit_dynamic(BitOut *bo, const GzChunk *c,
                            const uint8_t *ll_lens, const uint8_t *d_lens,
                            int hlit, int hdist,
                            const ClTok *clt, int nclt,
                            const uint8_t *cl_lens, int nclen) {
    bo_put(bo, 0, 1); /* BFINAL = 0 */
    bo_put(bo, 2, 2); /* BTYPE = 10 dynamic */
    bo_put(bo, (uint32_t)(hlit - 257), 5);
    bo_put(bo, (uint32_t)(hdist - 1), 5);
    bo_put(bo, (uint32_t)(nclen - 4), 4);
    for (int i = 0; i < nclen; i++) bo_put(bo, cl_lens[GZ_CL_ORDER[i]], 3);
    uint16_t cl_codes[19];
    gz_build_codes(cl_lens, 19, cl_codes);
    for (int i = 0; i < nclt; i++) {
        int s = clt[i].sym;
        bo_put(bo, cl_codes[s], cl_lens[s]);
        if (clt[i].ebits) bo_put(bo, clt[i].eval, clt[i].ebits);
    }
    uint16_t ll_codes[286], d_codes[30];
    gz_build_codes(ll_lens, 286, ll_codes);
    gz_build_codes(d_lens, 30, d_codes);
    for (size_t i = 0; i < c->ntoks; i++) {
        int len = c->toks[i].len;
        int dist = c->toks[i].dist;
        if (dist == 0) {
            bo_put(bo, ll_codes[len], ll_lens[len]);
        } else {
            int lc = gz_len_code(len);
            int ls = 257 + lc;
            bo_put(bo, ll_codes[ls], ll_lens[ls]);
            if (LEN_EXTRA[lc]) bo_put(bo, (uint32_t)(len - LEN_BASE[lc]), LEN_EXTRA[lc]);
            int dc = gz_dist_code(dist);
            bo_put(bo, d_codes[dc], d_lens[dc]);
            if (DIST_EXTRA[dc]) bo_put(bo, (uint32_t)(dist - DIST_BASE[dc]), DIST_EXTRA[dc]);
        }
    }
    bo_put(bo, ll_codes[256], ll_lens[256]);
}

static void gz_emit_fixed(BitOut *bo, const GzChunk *c) {
    bo_put(bo, 0, 1); /* BFINAL = 0 */
    bo_put(bo, 1, 2); /* BTYPE = 01 fixed */
    for (size_t i = 0; i < c->ntoks; i++) {
        int len = c->toks[i].len;
        int dist = c->toks[i].dist;
        if (dist == 0) {
            emit_fixed_lit(bo, len);
        } else {
            int lc = gz_len_code(len);
            emit_fixed_lit(bo, 257 + lc);
            if (LEN_EXTRA[lc]) bo_put(bo, (uint32_t)(len - LEN_BASE[lc]), LEN_EXTRA[lc]);
            int dc = gz_dist_code(dist);
            emit_fixed_dist(bo, dc);
            if (DIST_EXTRA[dc]) bo_put(bo, (uint32_t)(dist - DIST_BASE[dc]), DIST_EXTRA[dc]);
        }
    }
    emit_fixed_lit(bo, 256);
}

static void gz_emit_stored(BitOut *bo, const uint8_t *in, size_t start, size_t end) {
    bo_put(bo, 0, 1); /* BFINAL = 0 */
    bo_put(bo, 0, 2); /* BTYPE = 00 stored */
    if (bo->bitcnt > 0) {
        bo_put(bo, 0, 8 - bo->bitcnt);
    }
    size_t len = end - start;
    bo_put(bo, (uint32_t)(len & 0xFFFFu), 16);
    bo_put(bo, (uint32_t)((~len) & 0xFFFFu), 16);
    for (size_t i = start; i < end; i++) bo_put(bo, in[i], 8);
}

static int gz_flush_chunk(BitOut *bo, const uint8_t *in, GzChunk *c) {
    if (c->ntoks == 0) return 0;
    uint32_t ll_freq[286], d_freq[30];
    memset(ll_freq, 0, sizeof(ll_freq));
    memset(d_freq, 0, sizeof(d_freq));
    uint64_t extra_bits = 0;
    for (size_t i = 0; i < c->ntoks; i++) {
        int len = c->toks[i].len;
        int dist = c->toks[i].dist;
        if (dist == 0) {
            ll_freq[len]++;
        } else {
            int lc = gz_len_code(len);
            int dc = gz_dist_code(dist);
            ll_freq[257 + lc]++;
            d_freq[dc]++;
            extra_bits += LEN_EXTRA[lc] + DIST_EXTRA[dc];
        }
    }
    ll_freq[256]++;
    uint8_t ll_lens[286], d_lens[30];
    gz_build_lengths(ll_freq, 286, 15, ll_lens);
    gz_build_lengths(d_freq, 30, 15, d_lens);
    int hlit = 286;
    while (hlit > 257 && ll_lens[hlit - 1] == 0) hlit--;
    int hdist = 30;
    while (hdist > 1 && d_lens[hdist - 1] == 0) hdist--;
    uint8_t all[286 + 30];
    memcpy(all, ll_lens, (size_t)hlit);
    memcpy(all + hlit, d_lens, (size_t)hdist);
    int total = hlit + hdist;
    ClTok clt[640];
    uint32_t cl_freq[19];
    memset(cl_freq, 0, sizeof(cl_freq));
    int nclt = gz_rle_lengths(all, total, clt, 640, cl_freq);
    if (nclt < 0) return -1;
    uint8_t cl_lens[19];
    gz_build_lengths(cl_freq, 19, 7, cl_lens);
    int nclen = 19;
    while (nclen > 4 && cl_lens[GZ_CL_ORDER[nclen - 1]] == 0) nclen--;
    uint64_t dyn_bits = 3 + 5 + 5 + 4 + 3 * (uint64_t)nclen;
    for (int i = 0; i < nclt; i++) dyn_bits += cl_lens[clt[i].sym] + clt[i].ebits;
    for (int i = 0; i < 286; i++) if (ll_freq[i]) dyn_bits += (uint64_t)ll_freq[i] * ll_lens[i];
    for (int i = 0; i < 30; i++) if (d_freq[i]) dyn_bits += (uint64_t)d_freq[i] * d_lens[i];
    dyn_bits += extra_bits;
    uint64_t fix_bits = 3 + 7 + extra_bits;
    for (int i = 0; i < 286; i++) if (ll_freq[i]) fix_bits += (uint64_t)ll_freq[i] * gz_fixed_lit_len(i);
    for (int i = 0; i < 30; i++) if (d_freq[i]) fix_bits += (uint64_t)d_freq[i] * 5;
    size_t raw_len = c->chunk_end - c->chunk_start;
    uint64_t stored_bits = 3 + ((8 - ((bo->bitcnt + 3) & 7)) & 7) + 32 + (uint64_t)raw_len * 8;
    if (stored_bits <= dyn_bits && stored_bits <= fix_bits) {
        gz_emit_stored(bo, in, c->chunk_start, c->chunk_end);
    } else if (fix_bits <= dyn_bits) {
        gz_emit_fixed(bo, c);
    } else {
        gz_emit_dynamic(bo, c, ll_lens, d_lens, hlit, hdist, clt, nclt, cl_lens, nclen);
    }
    c->ntoks = 0;
    c->chunk_start = c->chunk_end;
    return 0;
}

static inline uint32_t gz_hash3(const uint8_t *p) {
    return (((uint32_t)p[0] << 10) ^ ((uint32_t)p[1] << 5) ^ (uint32_t)p[2]) & (GZ_HASH_SIZE - 1);
}

static inline int gz_find_match(const uint8_t *in, size_t n, size_t pos,
                                const int32_t *head, const int32_t *prev,
                                int max_chain, int nice_len, int *out_len, int *out_dist) {
    if (pos + 2 >= n) return 0;
    size_t max_len = n - pos;
    if (max_len > GZ_MAX_MATCH) max_len = GZ_MAX_MATCH;
    uint32_t h = gz_hash3(in + pos);
    int32_t cur = head[h];
    int best_len = 2;
    int best_dist = 0;
    int chain = 0;
    while (cur >= 0 && chain < max_chain) {
        if ((size_t)cur >= pos) break;
        size_t dist = pos - (size_t)cur;
        if (dist > GZ_WIN) break;
        if (in[(size_t)cur + (size_t)best_len] == in[pos + (size_t)best_len] &&
            in[(size_t)cur] == in[pos] && in[(size_t)cur + 1] == in[pos + 1]) {
            size_t len = 2;
            while (len < max_len && in[(size_t)cur + len] == in[pos + len]) len++;
            if ((int)len > best_len) {
                best_len = (int)len;
                best_dist = (int)dist;
                if (best_len >= nice_len) break;
            }
        }
        cur = prev[(size_t)cur & (GZ_WIN - 1)];
        chain++;
    }
    if (best_len >= 3) {
        *out_len = best_len;
        *out_dist = best_dist;
        return 1;
    }
    return 0;
}

static inline void gz_insert(const uint8_t *in, size_t n, size_t pos,
                             int32_t *head, int32_t *prev) {
    if (pos + 2 >= n) return;
    uint32_t h = gz_hash3(in + pos);
    prev[pos & (GZ_WIN - 1)] = head[h];
    head[h] = (int32_t)pos;
}

int cram_gzip_compress(const uint8_t *in, size_t n, int level, uint8_t **out, size_t *out_len) {
    if (!out || !out_len) return -1;
    *out = NULL;
    *out_len = 0;
    crc_init();
    int max_chain = 128, nice_len = 128;
    if (level <= 3) { max_chain = 32; nice_len = 32; }
    else if (level <= 5) { max_chain = 64; nice_len = 64; }
    else if (level >= 9) { max_chain = 1024; nice_len = 258; }
    else if (level >= 7) { max_chain = 512; nice_len = 258; }

    BitOut bo;
    memset(&bo, 0, sizeof(bo));
    if (bo_reserve(&bo, n / 2 + 1024) < 0) return -1;

    int32_t *head = (int32_t *)malloc(sizeof(int32_t) * GZ_HASH_SIZE);
    int32_t *prev = (int32_t *)malloc(sizeof(int32_t) * GZ_WIN);
    if (!head || !prev) { free(head); free(prev); free(bo.buf); return -1; }
    for (int i = 0; i < GZ_HASH_SIZE; i++) head[i] = -1;
    for (int i = 0; i < GZ_WIN; i++) prev[i] = -1;

    GzChunk c;
    memset(&c, 0, sizeof(c));
    size_t i = 0;
    while (i < n) {
        int len1 = 0, dist1 = 0;
        int has1 = gz_find_match(in, n, i, head, prev, max_chain, nice_len, &len1, &dist1);
        gz_insert(in, n, i, head, prev);
        if (has1) {
            int take_next = 0;
            int len2 = 0, dist2 = 0;
            if (len1 < nice_len && i + 1 < n) {
                int has2 = gz_find_match(in, n, i + 1, head, prev, max_chain, nice_len, &len2, &dist2);
                if (has2 && len2 > len1) take_next = 1;
            }
            if (take_next) {
                if (gz_tok_push(&c, in[i], 0) < 0) goto fail;
                gz_insert(in, n, i + 1, head, prev);
                if (gz_tok_push(&c, (uint16_t)len2, (uint16_t)dist2) < 0) goto fail;
                for (int k = 1; k < len2; k++) gz_insert(in, n, i + 1 + (size_t)k, head, prev);
                i += 1 + (size_t)len2;
            } else {
                if (gz_tok_push(&c, (uint16_t)len1, (uint16_t)dist1) < 0) goto fail;
                for (int k = 1; k < len1; k++) gz_insert(in, n, i + (size_t)k, head, prev);
                i += (size_t)len1;
            }
        } else {
            if (gz_tok_push(&c, in[i], 0) < 0) goto fail;
            i++;
        }
        c.chunk_end = i;
        if (c.chunk_end - c.chunk_start >= GZ_CHUNK_BYTES || c.ntoks >= GZ_CHUNK_TOKS) {
            if (gz_flush_chunk(&bo, in, &c) < 0) goto fail;
        }
        if (bo.err) goto fail;
    }
    if (c.ntoks > 0) {
        if (gz_flush_chunk(&bo, in, &c) < 0) goto fail;
    }
    /* Final empty fixed block with BFINAL=1. */
    bo_put(&bo, 1, 1);
    bo_put(&bo, 1, 2);
    emit_fixed_lit(&bo, 256);
    bo_flush(&bo);
    free(c.toks);
    free(head);
    free(prev);
    if (bo.err) { free(bo.buf); return -1; }

    size_t total = 10 + bo.len + 8;
    uint8_t *res = (uint8_t *)malloc(total);
    if (!res) { free(bo.buf); return -1; }
    res[0] = 0x1f; res[1] = 0x8b; res[2] = 8; res[3] = 0;
    res[4] = 0; res[5] = 0; res[6] = 0; res[7] = 0;
    res[8] = 0; res[9] = 0xff;
    memcpy(res + 10, bo.buf, bo.len);
    uint32_t crc = cram_crc32(0, in, n);
    uint32_t isize = (uint32_t)(n & 0xFFFFFFFFu);
    size_t p = 10 + bo.len;
    res[p++] = (uint8_t)(crc & 0xFFu);
    res[p++] = (uint8_t)((crc >> 8) & 0xFFu);
    res[p++] = (uint8_t)((crc >> 16) & 0xFFu);
    res[p++] = (uint8_t)((crc >> 24) & 0xFFu);
    res[p++] = (uint8_t)(isize & 0xFFu);
    res[p++] = (uint8_t)((isize >> 8) & 0xFFu);
    res[p++] = (uint8_t)((isize >> 16) & 0xFFu);
    res[p++] = (uint8_t)((isize >> 24) & 0xFFu);
    free(bo.buf);
    *out = res;
    *out_len = total;
    return 0;

fail:
    free(c.toks);
    free(head);
    free(prev);
    free(bo.buf);
    return -1;
}
