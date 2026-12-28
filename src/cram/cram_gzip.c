#include "cram_gzip.h"
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* CRC-32                                                             */
/* ------------------------------------------------------------------ */

static uint32_t crc_table[256];
static int crc_ready = 0;

static void crc_init(void) {
    if (crc_ready) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        crc_table[i] = c;
    }
    crc_ready = 1;
}

uint32_t cram_crc32(uint32_t crc, const uint8_t *data, size_t len) {
    crc_init();
    uint32_t c = crc ^ 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        c = crc_table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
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
    o->crc = crc_table[(o->crc ^ b) & 0xFFu] ^ (o->crc >> 8);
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
            crc = crc_table[(crc ^ src[i]) & 0xFFu] ^ (crc >> 8);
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

#define GZ_HASH_BITS 15
#define GZ_HASH_SIZE (1 << GZ_HASH_BITS)
#define GZ_MAX_CHAIN 64

static inline uint32_t gz_hash3(const uint8_t *p) {
    return (((uint32_t)p[0] << 10) ^ ((uint32_t)p[1] << 5) ^ (uint32_t)p[2]) & (GZ_HASH_SIZE - 1);
}

int cram_gzip_compress(const uint8_t *in, size_t n, int level, uint8_t **out, size_t *out_len) {
    (void)level;
    if (!out || !out_len) return -1;
    *out = NULL;
    *out_len = 0;
    crc_init();
    BitOut bo;
    memset(&bo, 0, sizeof(bo));
    if (bo_reserve(&bo, n / 2 + 1024) < 0) return -1;
    bo_put(&bo, 1, 1); /* BFINAL */
    bo_put(&bo, 1, 2); /* BTYPE = 01 fixed Huffman */

    int32_t *head = (int32_t *)malloc(sizeof(int32_t) * GZ_HASH_SIZE);
    int32_t *prev = (int32_t *)malloc(sizeof(int32_t) * 32768);
    if (!head || !prev) { free(head); free(prev); free(bo.buf); return -1; }
    for (int i = 0; i < GZ_HASH_SIZE; i++) head[i] = -1;
    for (int i = 0; i < 32768; i++) prev[i] = -1;

    size_t i = 0;
    while (i < n) {
        int best_len = 0;
        int best_dist = 0;
        if (i + 2 < n) {
            uint32_t h = gz_hash3(in + i);
            int32_t cur = head[h];
            int chain = 0;
            size_t max_len = n - i;
            if (max_len > 258) max_len = 258;
            while (cur >= 0 && chain < GZ_MAX_CHAIN) {
                if ((size_t)cur >= i) break;
                size_t dist = i - (size_t)cur;
                if (dist > 32768) break;
                if (in[(size_t)cur + (size_t)best_len] == in[i + (size_t)best_len]) {
                    size_t len = 0;
                    while (len < max_len && in[(size_t)cur + len] == in[i + len]) len++;
                    if ((int)len > best_len) {
                        best_len = (int)len;
                        best_dist = (int)dist;
                        if (len == max_len) break;
                    }
                }
                cur = prev[(size_t)cur & 32767u];
                chain++;
            }
            prev[i & 32767u] = head[h];
            head[h] = (int32_t)i;
        }
        if (best_len >= 3) {
            emit_match(&bo, best_len, best_dist);
            for (int k = 1; k < best_len; k++) {
                size_t j = i + (size_t)k;
                if (j + 2 < n) {
                    uint32_t h2 = gz_hash3(in + j);
                    prev[j & 32767u] = head[h2];
                    head[h2] = (int32_t)j;
                }
            }
            i += (size_t)best_len;
        } else {
            emit_fixed_lit(&bo, in[i]);
            i++;
        }
        if (bo.err) break;
    }
    emit_fixed_lit(&bo, 256);
    bo_flush(&bo);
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
}
