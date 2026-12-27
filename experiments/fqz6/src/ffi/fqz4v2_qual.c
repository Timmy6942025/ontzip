// FQZ4 v2 quality decoder in C (FFI hot kernel): parses the FQZ4 v2 quality
// section (hierarchical pruned context tables + 4-way interleaved rANS) and
// decodes quality bytes into the output slice.  Mirrors src/fastq/cm_v2_qual.blood.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define RANS_L 8388608u
#define QUAL_M 4096u
#define QUAL_COARSE 256u

static inline uint32_t rd_u32(const uint8_t *p) {
    uint32_t v; memcpy(&v, p, 4); return v;
}

typedef struct {
    uint32_t x;
    uint64_t pos, slen;
    uint64_t r, r_end;
    uint64_t j, L;
    uint64_t seq_pos, qual_pos;
    uint64_t prev1, prev2, prevb, run, hp, b_next;
    int alive;
} Chunk;

typedef struct {
    uint32_t K;
    uint8_t alphabet[256];
    uint16_t *tables_cums;
    uint32_t *packed;
    uint8_t *coarse;
    uint16_t *idx0, *idx1, *idx2, *idx3, *idx4;
    uint8_t *streams[4];
    uint64_t slens[4];
    uint32_t xs[4];
    uint64_t poss[4];
    uint64_t ntables;
} QDec;

static const uint8_t HP_LUT[64] = {
    0, 0, 1, 2, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6,
};

static int valid_freqs(const uint16_t *f, int A, uint32_t M) {
    uint32_t sum = 0;
    for (int i = 0; i < A; i++) { if (f[i] > M) return 0; sum += f[i]; }
    return sum == M;
}

static void build_cums(const uint16_t *f, uint16_t *c, int A) {
    uint32_t acc = 0;
    for (int i = 0; i < A; i++) { c[i] = (uint16_t)acc; acc += f[i]; }
}

static int byte_rans_decode(const uint8_t *d, size_t dlen, uint64_t n, const uint16_t *freqs, const uint16_t *cums, const uint8_t *slot_sym, uint8_t *out, size_t *used) {
    if (dlen < 4) return 0;
    uint32_t x = rd_u32(d);
    size_t pos = 4;
    for (uint64_t i = 0; i < n; i++) {
        uint32_t slot = x & 4095;
        uint8_t sym = slot_sym[slot];
        uint32_t f = freqs[sym], c = cums[sym];
        out[i] = sym;
        x = f * (x >> 12) + slot - c;
        while (x < RANS_L) {
            if (pos >= dlen) return 0;
            x = (x << 8) | d[pos++];
        }
    }
    *used = pos;
    return 1;
}

static int decompress_bytes(const uint8_t *src, size_t srclen, size_t *pos_io, uint8_t *dst, size_t dstcap) {
    size_t pos = *pos_io;
    if (pos + 520 > srclen) return 0;
    uint16_t freqs[256], cums[256];
    for (int i = 0; i < 256; i++) freqs[i] = (uint16_t)(src[pos + 2 * i] | (src[pos + 2 * i + 1] << 8));
    pos += 512;
    uint32_t raw_len = rd_u32(src + pos), comp_len = rd_u32(src + pos + 4);
    pos += 8;
    if (pos + comp_len > srclen) return 0;
    if (raw_len > dstcap) return 0;
    if (!valid_freqs(freqs, 256, 4096)) return 0;
    build_cums(freqs, cums, 256);
    uint8_t slot[4096];
    for (int s = 0; s < 256; s++) {
        uint32_t c = cums[s], f = freqs[s];
        for (uint32_t t = 0; t < f; t++) slot[c + t] = (uint8_t)s;
    }
    size_t used = 0;
    if (!byte_rans_decode(src + pos, comp_len, raw_len, freqs, cums, slot, dst, &used)) return 0;
    if (used != comp_len) return 0;
    *pos_io = pos + comp_len;
    return 1;
}

typedef struct {
    uint32_t x;
    size_t pos, len;
    const uint8_t *d;
    const uint16_t *tfreqs, *tcums;
    const uint8_t *tslot;
} TblDec;

static inline int tbl_byte(TblDec *t, uint32_t tab, uint8_t *out) {
    uint32_t slot = t->x & 4095;
    uint8_t sym = t->tslot[tab * 4096 + slot];
    uint32_t f = t->tfreqs[tab * 256 + sym];
    uint32_t c = t->tcums[tab * 256 + sym];
    t->x = f * (t->x >> 12) + slot - c;
    while (t->x < RANS_L) {
        if (t->pos >= t->len) return 0;
        t->x = (t->x << 8) | t->d[t->pos++];
    }
    *out = sym;
    return 1;
}

static int read_varint_tbl(TblDec *t, uint64_t *out) {
    uint64_t v = 0; int sh = 0;
    for (;;) {
        uint8_t b;
        if (!tbl_byte(t, 0, &b)) return 0;
        v |= (uint64_t)(b & 127) << sh;
        if ((b & 128) == 0) break;
        sh += 7;
        if (sh >= 64) return 0;
    }
    *out = v;
    return 1;
}

static int decode_one_table(TblDec *t, uint32_t K, uint16_t *freqs, uint16_t *tables_cums, uint64_t *ntables, uint64_t *tdec) {
    uint64_t npres;
    if (!read_varint_tbl(t, &npres)) return 0;
    (*tdec)++;
    if (npres == 0 || npres > K) return 0;
    memset(freqs, 0, sizeof(uint16_t) * K);
    int64_t prev_sym = -1;
    for (uint64_t i = 0; i < npres; i++) {
        uint8_t delta;
        if (!tbl_byte(t, 1, &delta)) return 0;
        (*tdec)++;
        int64_t sym = prev_sym + 1 + (int64_t)delta;
        if (sym < 0 || sym >= (int64_t)K) return 0;
        uint64_t fv = 0; int fsh = 0; int first = 1;
        for (;;) {
            uint8_t fb;
            if (!tbl_byte(t, first ? 2 : 3, &fb)) return 0;
            (*tdec)++;
            first = 0;
            fv |= (uint64_t)(fb & 127) << fsh;
            if ((fb & 128) == 0) break;
            fsh += 7;
            if (fsh >= 64) return 0;
        }
        if (fv == 0 || fv > QUAL_M) return 0;
        freqs[sym] = (uint16_t)fv;
        prev_sym = sym;
    }
    uint32_t acc = 0;
    uint64_t base = (*ntables) * (K + 1);
    for (uint32_t s = 0; s < K; s++) { tables_cums[base + s] = (uint16_t)acc; acc += freqs[s]; }
    if (acc != QUAL_M) return 0;
    tables_cums[base + K] = (uint16_t)acc;
    if (*ntables >= 65535) return 0;
    (*ntables)++;
    return 1;
}

static void free_qdec(QDec *q) {
    free(q->tables_cums); free(q->packed); free(q->coarse);
    free(q->idx0); free(q->idx1); free(q->idx2); free(q->idx3); free(q->idx4);
    for (int i = 0; i < 4; i++) free(q->streams[i]);
}

static int qual_init(const uint8_t *sec, size_t seclen, QDec *q) {
    memset(q, 0, sizeof(*q));
    if (seclen < 1) return 0;
    size_t pos = 0;
    uint32_t K = sec[pos++];
    if (K == 0 || K > 256 || pos + K > seclen) return 0;
    q->K = K;
    memcpy(q->alphabet, sec + pos, K);
    pos += K;
    uint64_t nB = (uint64_t)(K + 1) * 5 * 7;
    uint64_t nC2 = nB * 9, nC3 = nC2 * 5, nC4 = nC3 * 4, nC5 = nC4 * 5;
    uint64_t bm1 = (nC2 + 7) / 8, bm2 = (nC3 + 7) / 8, bm3 = (nC4 + 7) / 8, bm4 = (nC5 + 7) / 8;
    if (pos + 8 + 2048 > seclen) return 0;
    uint32_t tbl_raw_len = rd_u32(sec + pos), tbl_comp_len = rd_u32(sec + pos + 4);
    pos += 8;
    uint16_t tfreqs[4 * 256], tcums[4 * 256];
    for (int i = 0; i < 1024; i++) tfreqs[i] = (uint16_t)(sec[pos + 2 * i] | (sec[pos + 2 * i + 1] << 8));
    pos += 2048;
    for (int t = 0; t < 4; t++) if (!valid_freqs(tfreqs + t * 256, 256, 4096)) return 0;
    for (int t = 0; t < 4; t++) build_cums(tfreqs + t * 256, tcums + t * 256, 256);
    uint8_t *tslot = (uint8_t *)malloc(4 * 4096);
    if (!tslot) return 0;
    for (int t = 0; t < 4; t++) {
        for (int s = 0; s < 256; s++) {
            uint32_t c = tcums[t * 256 + s], f = tfreqs[t * 256 + s];
            for (uint32_t u = 0; u < f; u++) tslot[t * 4096 + c + u] = (uint8_t)s;
        }
    }
    if (pos + tbl_comp_len > seclen || tbl_comp_len < 4) { free(tslot); return 0; }
    const uint8_t *tcomp = sec + pos;
    pos += tbl_comp_len;
    uint64_t bm_raw_len = bm1 + bm2 + bm3 + bm4;
    uint8_t *bm = (uint8_t *)calloc(1, bm_raw_len ? bm_raw_len : 1);
    if (!bm) { free(tslot); return 0; }
    if (!decompress_bytes(sec, seclen, &pos, bm, bm_raw_len)) { free(tslot); free(bm); return 0; }
    TblDec td;
    td.x = rd_u32(tcomp);
    td.pos = 4; td.len = tbl_comp_len; td.d = tcomp;
    td.tfreqs = tfreqs; td.tcums = tcums; td.tslot = tslot;
    uint64_t tdec = 0;
    uint64_t max_tables = 65535;
    q->tables_cums = (uint16_t *)malloc(sizeof(uint16_t) * max_tables * (K + 1));
    if (!q->tables_cums) { free(tslot); free(bm); return 0; }
    uint64_t ntables = 1;
    uint32_t ubase = QUAL_M / K, urem = QUAL_M % K, uacc = 0;
    for (uint32_t s = 0; s < K; s++) { q->tables_cums[s] = (uint16_t)uacc; uacc += ubase + (s < urem ? 1 : 0); }
    q->tables_cums[K] = (uint16_t)uacc;
    uint16_t *freqs = (uint16_t *)malloc(sizeof(uint16_t) * K);
    q->idx0 = (uint16_t *)calloc(nB, sizeof(uint16_t));
    q->idx1 = (uint16_t *)calloc(nC2, sizeof(uint16_t));
    q->idx2 = (uint16_t *)calloc(nC3, sizeof(uint16_t));
    q->idx3 = (uint16_t *)calloc(nC4, sizeof(uint16_t));
    q->idx4 = (uint16_t *)calloc(nC5, sizeof(uint16_t));
    int ok = freqs && q->idx0 && q->idx1 && q->idx2 && q->idx3 && q->idx4;
    for (uint64_t b2 = 0; ok && b2 < nB; b2++) {
        uint64_t npres;
        if (!read_varint_tbl(&td, &npres)) { ok = 0; break; }
        tdec++;
        if (npres == 0) { q->idx0[b2] = 0; continue; }
        if (npres > K) { ok = 0; break; }
        memset(freqs, 0, sizeof(uint16_t) * K);
        int64_t prev_sym = -1;
        for (uint64_t i = 0; i < npres && ok; i++) {
            uint8_t delta;
            if (!tbl_byte(&td, 1, &delta)) { ok = 0; break; }
            tdec++;
            int64_t sym = prev_sym + 1 + (int64_t)delta;
            if (sym < 0 || sym >= (int64_t)K) { ok = 0; break; }
            uint64_t fv = 0; int fsh = 0, first = 1;
            for (;;) {
                uint8_t fb;
                if (!tbl_byte(&td, first ? 2 : 3, &fb)) { ok = 0; break; }
                tdec++; first = 0;
                fv |= (uint64_t)(fb & 127) << fsh;
                if ((fb & 128) == 0) break;
                fsh += 7;
                if (fsh >= 64) { ok = 0; break; }
            }
            if (!ok) break;
            if (fv == 0 || fv > QUAL_M) { ok = 0; break; }
            freqs[sym] = (uint16_t)fv;
            prev_sym = sym;
        }
        if (!ok) break;
        uint32_t acc = 0;
        uint64_t base = ntables * (K + 1);
        for (uint32_t s = 0; s < K; s++) { q->tables_cums[base + s] = (uint16_t)acc; acc += freqs[s]; }
        if (acc != QUAL_M) { ok = 0; break; }
        q->tables_cums[base + K] = (uint16_t)acc;
        if (ntables >= 65535) { ok = 0; break; }
        q->idx0[b2] = (uint16_t)ntables;
        ntables++;
    }
    uint64_t o1 = bm1, o2 = o1 + bm2, o3 = o2 + bm3;
    for (uint64_t ctx = 0; ok && ctx < nC2; ctx++) {
        uint16_t parent = q->idx0[ctx / 9];
        if ((bm[ctx >> 3] >> (ctx & 7)) & 1) {
            if (!decode_one_table(&td, K, freqs, q->tables_cums, &ntables, &tdec)) { ok = 0; break; }
            q->idx1[ctx] = (uint16_t)(ntables - 1);
        } else q->idx1[ctx] = parent;
    }
    for (uint64_t ctx = 0; ok && ctx < nC3; ctx++) {
        uint16_t parent = q->idx1[ctx / 5];
        if ((bm[o1 + (ctx >> 3)] >> (ctx & 7)) & 1) {
            if (!decode_one_table(&td, K, freqs, q->tables_cums, &ntables, &tdec)) { ok = 0; break; }
            q->idx2[ctx] = (uint16_t)(ntables - 1);
        } else q->idx2[ctx] = parent;
    }
    for (uint64_t ctx = 0; ok && ctx < nC4; ctx++) {
        uint16_t parent = q->idx2[ctx / 4];
        if ((bm[o2 + (ctx >> 3)] >> (ctx & 7)) & 1) {
            if (!decode_one_table(&td, K, freqs, q->tables_cums, &ntables, &tdec)) { ok = 0; break; }
            q->idx3[ctx] = (uint16_t)(ntables - 1);
        } else q->idx3[ctx] = parent;
    }
    for (uint64_t ctx = 0; ok && ctx < nC5; ctx++) {
        uint16_t parent = q->idx3[ctx / 5];
        if ((bm[o3 + (ctx >> 3)] >> (ctx & 7)) & 1) {
            if (!decode_one_table(&td, K, freqs, q->tables_cums, &ntables, &tdec)) { ok = 0; break; }
            q->idx4[ctx] = (uint16_t)(ntables - 1);
        } else q->idx4[ctx] = parent;
    }
    free(freqs); free(bm); free(tslot);
    if (!ok) return 0;
    if (tdec != tbl_raw_len || td.pos != tbl_comp_len || td.x != RANS_L) return 0;
    q->ntables = ntables;
    q->coarse = (uint8_t *)malloc(ntables * QUAL_COARSE);
    q->packed = (uint32_t *)malloc(sizeof(uint32_t) * ntables * K);
    if (!q->coarse || !q->packed) return 0;
    for (uint64_t tix = 0; tix < ntables; tix++) {
        uint64_t cbase = tix * (K + 1), obase = tix * QUAL_COARSE;
        uint64_t ss = 0;
        for (uint64_t b = 0; b < QUAL_COARSE; b++) {
            uint64_t slot = b * 16;
            while (ss + 1 < K && q->tables_cums[cbase + ss + 1] <= slot) ss++;
            q->coarse[obase + b] = (uint8_t)ss;
        }
        uint64_t pbase = tix * K;
        for (uint32_t s = 0; s < K; s++) {
            uint32_t cum = q->tables_cums[cbase + s];
            uint32_t freq = q->tables_cums[cbase + s + 1] - cum;
            q->packed[pbase + s] = (cum << 16) | freq;
        }
    }
    for (int g = 0; g < 4; g++) {
        if (pos + 4 > seclen) return 0;
        uint32_t slen = rd_u32(sec + pos);
        pos += 4;
        if (slen < 4 || pos + slen > seclen) return 0;
        q->streams[g] = (uint8_t *)calloc(1, (size_t)slen + 8);
        if (!q->streams[g]) return 0;
        memcpy(q->streams[g], sec + pos, slen);
        q->slens[g] = slen;
        q->xs[g] = rd_u32(sec + pos);
        q->poss[g] = 4;
        pos += slen;
    }
    if (pos != seclen) return 0;
    return 1;
}

static inline int chunk_next(Chunk *c, const QDec *q, const uint64_t *lens, const uint64_t *seq_off, const uint64_t *qual_off, const uint8_t *base_lut, const uint8_t *out) {
    while (c->r < c->r_end) {
        uint64_t L = lens[c->r];
        if (L > 0) {
            c->L = L; c->j = 0;
            c->seq_pos = seq_off[c->r];
            c->qual_pos = qual_off[c->r];
            c->prev1 = q->K; c->prev2 = q->K; c->prevb = 4; c->run = 1; c->hp = 0;
            c->b_next = base_lut[out[c->seq_pos]];
            c->r++;
            return 1;
        }
        c->r++;
    }
    c->alive = 0;
    return 0;
}

static inline void chunk_step(Chunk *c, const QDec *q, const uint8_t *stream, const uint8_t *base_lut, uint8_t *out) {
    const uint32_t K = q->K;
    uint64_t b = c->b_next;
    if (b != c->prevb) c->hp = 1; else if (c->hp < 20) c->hp++;
    uint64_t hp7 = HP_LUT[c->hp & 63];
    uint64_t pb = c->prevb;
    uint64_t nb = base_lut[out[c->seq_pos + 1]];
    c->b_next = nb;
    uint64_t qr = (c->run >= 4) ? 3 : (c->run - 1);
    uint64_t d2;
    if (c->prev2 == K) d2 = 8;
    else { uint64_t diff = c->prev2 > c->prev1 ? c->prev2 - c->prev1 : c->prev1 - c->prev2; d2 = diff > 7 ? 7 : diff; }
    uint64_t c5 = ((((((c->prev1 * 5 + b) * 7 + hp7) * 9 + d2) * 5 + pb) * 4 + qr) * 5 + nb);
    uint64_t ti = q->idx4[c5];
    uint64_t pbase = ti * K;
    uint32_t x = c->x;
    uint32_t slot = x & 4095;
    uint64_t lo = q->coarse[ti * 256 + (slot >> 4)];
    uint32_t pk = q->packed[pbase + lo];
    uint32_t cum = pk >> 16, freq = pk & 0xFFFF;
    if (slot >= cum + freq) {
        uint64_t lo1 = lo + 1;
        uint32_t pk1 = q->packed[pbase + lo1];
        uint32_t c1 = pk1 >> 16, f1 = pk1 & 0xFFFF;
        if (slot < c1 + f1 || lo1 + 1 >= K) { lo = lo1; cum = c1; freq = f1; }
        else {
            uint64_t lo2 = lo1 + 1;
            uint32_t pk2 = q->packed[pbase + lo2];
            uint32_t c2 = pk2 >> 16, f2 = pk2 & 0xFFFF;
            if (slot < c2 + f2 || lo2 + 1 >= K) { lo = lo2; cum = c2; freq = f2; }
            else {
                uint64_t lx = lo2 + 1;
                const uint16_t *tc = q->tables_cums + ti * (K + 1);
                while (lx + 1 < K && tc[lx + 1] <= slot) lx++;
                lo = lx;
                uint32_t pkx = q->packed[pbase + lx];
                cum = pkx >> 16; freq = pkx & 0xFFFF;
            }
        }
    }
    uint32_t x0 = freq * (x >> 12) + slot - cum;
    uint32_t b0 = stream[c->pos];
    uint32_t b1 = stream[c->pos + 1];
    int need1 = x0 < RANS_L;
    uint32_t x1 = (x0 << 8) | b0;
    uint32_t xa = need1 ? x1 : x0;
    int need2 = need1 && (x1 < RANS_L);
    uint32_t x2 = (x1 << 8) | b1;
    c->x = need2 ? x2 : xa;
    c->pos += (uint64_t)need1 + (uint64_t)need2;
    uint64_t qv = lo;
    out[c->qual_pos] = q->alphabet[qv];
    if (c->j >= 1) { if (qv == c->prev1) c->run++; else c->run = 1; }
    c->prev2 = c->prev1;
    c->prev1 = qv;
    c->prevb = b;
    c->j++;
    c->seq_pos++;
    c->qual_pos++;
}

// Full entry point with explicit bounds (4 chunks).
int64_t fqz4v2_qual_decode_b(const uint8_t *sec, size_t seclen,
                             const uint64_t *lens, size_t lens_len,
                             const uint64_t *seq_off, size_t seq_off_len,
                             const uint64_t *qual_off, size_t qual_off_len,
                             const uint64_t *bounds, size_t bounds_len,
                             const uint8_t *base_lut, size_t base_lut_len,
                             uint8_t *out, size_t out_len) {
    (void)lens_len; (void)seq_off_len; (void)qual_off_len; (void)bounds_len; (void)base_lut_len; (void)out_len;
    QDec q;
    if (!qual_init(sec, seclen, &q)) { free_qdec(&q); return -1; }
    Chunk cs[4];
    for (int c = 0; c < 4; c++) {
        Chunk *ch = &cs[c];
        memset(ch, 0, sizeof(*ch));
        ch->x = q.xs[c];
        ch->pos = q.poss[c];
        ch->slen = q.slens[c];
        ch->r = bounds[c];
        ch->r_end = bounds[c + 1];
        ch->prev1 = q.K; ch->prev2 = q.K; ch->prevb = 4; ch->run = 1;
        ch->alive = 1;
        if (!chunk_next(ch, &q, lens, seq_off, qual_off, base_lut, out)) ch->alive = 0;
    }
    int alive = cs[0].alive + cs[1].alive + cs[2].alive + cs[3].alive;
    while (alive > 0) {
        for (int c = 0; c < 4; c++) {
            Chunk *ch = &cs[c];
            if (!ch->alive) continue;
            chunk_step(ch, &q, q.streams[c], base_lut, out);
            if (ch->j == ch->L) {
                if (!chunk_next(ch, &q, lens, seq_off, qual_off, base_lut, out)) alive--;
            }
        }
    }
    int ok = 1;
    for (int c = 0; c < 4; c++) {
        if (cs[c].x != RANS_L || cs[c].pos != cs[c].slen) ok = 0;
    }
    free_qdec(&q);
    return ok ? 0 : -3;
}
