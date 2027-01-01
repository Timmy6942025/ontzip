// BAMZ v2 codec: learned quality model + specialized aux encoders
#include "bamz2_common.h"
#include "bamz2_bam.h"
#include "bamz2_feat.h"
#include "sf_lzma.h"
#define bamz2_model_data bamz2_model_v4_data
#include "bamz2_model.h"
#undef bamz2_model_data
#define bamz2_model_data bamz2_model_v5_data
#include "bamz2_model_v5.h"
#undef bamz2_model_data
#ifdef BAMZ2_CLI
#include <zlib.h>
#endif
#include <time.h>
#include <pthread.h>
#include <stdatomic.h>
#include <unistd.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#endif

#define BAMZ2_VERSION 6
#define BAMZ2_VER_V5 5
#define BAMZ2_VER_V4 4
#define SEC_META 0
#define SEC_NAMES 1
#define SEC_CIGAR 2
#define SEC_QUAL 3
#define SEC_SEQ 4
#define SEC_AUX_MM 5
#define SEC_AUX_MD 6
#define SEC_AUX_ML 7
#define SEC_AUX_REST 8
#define SEC_AUX_STRUCT 9
#define SEC_MISC 10
#define N_SECTIONS 11
#define METHOD_RAW 0
#define METHOD_ZSTD 1
#define METHOD_RANGE 2
#define METHOD_QUAL 3
#define METHOD_AUX 4
#define ZSTD_LEVEL 19
#define PFLAG_GLOBAL 8
static int g_aux_raw = 0;
typedef struct { uint32_t rec, prim, off; uint8_t flags; } DedupEnt;
typedef struct { uint8_t *p; size_t len; } Bamz2Buf;
static const DedupEnt *g_gdedup = NULL;
static int g_gdedup_n = 0;
#define COUNT_LIMIT 4096

static int b2_fast_cores(void) {
#if defined(__APPLE__)
    int n = 0; size_t sz = sizeof(n);
    if (sysctlbyname("hw.perflevel0.physicalcpu", &n, &sz, NULL, 0) == 0 && n > 0) return n;
#endif
    long m = sysconf(_SC_NPROCESSORS_ONLN);
    return m > 0 ? (int)m : 4;
}

// ---------- aux token parsing ----------
typedef struct { uint8_t tag0, tag1, typ; const uint8_t *val; uint32_t vlen; uint32_t raw_len; } Tok;
static int parse_aux_tokens(const uint8_t *aux, size_t n, Tok *toks, int max_toks) {
    size_t p = 0; int nt = 0;
    while (p < n) {
        if (p + 3 > n || nt >= max_toks) return -1;
        uint8_t t0 = aux[p], t1 = aux[p+1], typ = aux[p+2]; p += 3;
        const uint8_t *v = aux + p; uint32_t vlen = 0;
        if (typ == 'A' || typ == 'c' || typ == 'C') vlen = 1;
        else if (typ == 's' || typ == 'S') vlen = 2;
        else if (typ == 'i' || typ == 'I' || typ == 'f') vlen = 4;
        else if (typ == 'Z' || typ == 'H') {
            size_t e = p; while (e < n && aux[e] != 0) e++;
            if (e >= n) return -1;
            vlen = (uint32_t)(e - p); p = e + 1;
            toks[nt++] = (Tok){t0, t1, typ, v, vlen, (uint32_t)(3 + vlen + 1)};
            continue;
        } else if (typ == 'B') {
            if (p + 5 > n) return -1;
            uint8_t st = aux[p]; uint32_t cnt = rd_u32(aux, p + 1); p += 5;
            size_t sz = (st == 'c' || st == 'C') ? 1 : ((st == 's' || st == 'S') ? 2 : 4);
            if ((uint64_t)cnt * sz > n - p) return -1;
            vlen = 5 + cnt * (uint32_t)sz; p += (size_t)cnt * sz;
            toks[nt++] = (Tok){t0, t1, typ, v, vlen, 3 + vlen};
            continue;
        } else return -1;
        if (p + vlen > n) return -1;
        p += vlen;
        toks[nt++] = (Tok){t0, t1, typ, v, vlen, 3 + vlen};
    }
    return nt;
}

static int64_t tok_num_val(const Tok *t) {
    if (t->typ == 'c') return (int8_t)t->val[0];
    if (t->typ == 's') return (int16_t)rd_u16(t->val, 0);
    if (t->typ == 'i') return rd_i32(t->val, 0);
    if (t->typ == 'C') return t->val[0];
    if (t->typ == 'S') return rd_u16(t->val, 0);
    return rd_u32(t->val, 0);
}
static uint8_t derive_num_type(int64_t val) {
    if (val < 0) return (val >= -128) ? 'c' : ((val >= -32768) ? 's' : 'i');
    return (val <= 255) ? 'C' : ((val <= 65535) ? 'S' : 'I');
}
static void buf_put_dec(Buf *out, uint64_t v) {
    char tmp[24]; int n = 0;
    if (v == 0) { buf_put(out, '0'); return; }
    while (v > 0) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n > 0) buf_put(out, (uint8_t)tmp[--n]);
}
// build MD string from cigar/seq/ref (matches Blood build_md)
static int build_md(const uint32_t *cig, int n_cig, const uint8_t *seq_nib, uint64_t seq_off, uint32_t l_seq,
                    const uint8_t *ref, uint64_t rlen, int64_t pos, Buf *out) {
    out->len = 0;
    int64_t rp = pos; uint64_t sp = 0, mrun = 0;
    for (int j = 0; j < n_cig; j++) {
        uint32_t c = cig[j]; int op = c & 15; uint64_t len = c >> 4;
        if (op == 0 || op == 7 || op == 8) {
            for (uint64_t k = 0; k < len; k++) {
                if (sp >= l_seq) return 0;
                uint8_t nib = (sp & 1) ? (seq_nib[seq_off + (sp >> 1)] & 15) : (seq_nib[seq_off + (sp >> 1)] >> 4);
                uint8_t rb = b2_nib_base(nib);
                uint8_t fb = (rp >= 0 && (uint64_t)rp < rlen) ? ref[rp] : 'N';
                if (rb == fb) mrun++;
                else { buf_put_dec(out, mrun); buf_put(out, fb); mrun = 0; }
                rp++; sp++;
            }
        } else if (op == 1) sp += len;
        else if (op == 2) {
            buf_put_dec(out, mrun); buf_put(out, '^'); mrun = 0;
            for (uint64_t k = 0; k < len; k++) {
                uint8_t fb = (rp >= 0 && (uint64_t)rp < rlen) ? ref[rp] : 'N';
                buf_put(out, fb); rp++;
            }
        } else if (op == 3) rp += (int64_t)len;
        else if (op == 4) sp += len;
    }
    buf_put_dec(out, mrun);
    return 1;
}

static int is_uuid_name(const uint8_t *nm, uint32_t len) {
    if (len != 36) return 0;
    for (uint32_t i = 0; i < 36; i++) {
        if (i == 8 || i == 13 || i == 18 || i == 23) { if (nm[i] != '-') return 0; }
        else { uint8_t c = nm[i]; if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return 0; }
    }
    return 1;
}
static int hexval(uint8_t c) { if (c >= '0' && c <= '9') return c - '0'; if (c >= 'a' && c <= 'f') return c - 'a' + 10; if (c >= 'A' && c <= 'F') return c - 'A' + 10; return 0; }
static void push_uuid_bytes(Buf *out, const uint8_t *nm) {
    static const int pos[16] = {0,2,4,6, 9,11, 14,16, 19,21, 24,26,28,30,32,34};
    for (int i = 0; i < 16; i++) buf_put(out, (uint8_t)((hexval(nm[pos[i]]) << 4) | hexval(nm[pos[i]+1])));
}
static void push_uuid_str(Buf *out, const uint8_t *b) {
    static const char *H = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) buf_put(out, '-');
        buf_put(out, (uint8_t)H[b[i] >> 4]); buf_put(out, (uint8_t)H[b[i] & 15]);
    }
}


// ---------- v5 META columnar + NAMES bit-packed helpers ----------
static void meta_encode_col(Buf *meta, const Rec *recs, int n_recs, const uint32_t *name_idx) {
    Buf cols[10];
    for (int j = 0; j < 10; j++) buf_init(&cols[j], (size_t)n_recs * (j == 2 ? 1 : 2) + 16);
    int32_t prev_ref = 0, prev_pos = 0;
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        buf_put_varint(&cols[0], zigzag64((int64_t)r->ref_id - prev_ref));
        if (r->ref_id == prev_ref) buf_put_varint(&cols[1], zigzag64((int64_t)r->pos - prev_pos));
        else buf_put_varint(&cols[1], zigzag64(r->pos));
        buf_put(&cols[2], r->mapq);
        buf_put_varint(&cols[3], r->flag);
        buf_put_varint(&cols[4], r->l_seq);
        buf_put_varint(&cols[5], r->n_cig);
        buf_put_varint(&cols[6], zigzag64(r->nref));
        buf_put_varint(&cols[7], zigzag64(r->npos));
        buf_put_varint(&cols[8], zigzag64(r->tlen));
        buf_put_varint(&cols[9], name_idx[i]);
        prev_ref = r->ref_id; prev_pos = r->pos;
    }
    for (int j = 0; j < 10; j++) buf_put_varint(meta, cols[j].len);
    for (int j = 0; j < 10; j++) { buf_putn(meta, cols[j].p, cols[j].len); buf_free(&cols[j]); }
}
static int meta_decode_col(const uint8_t *mp, size_t mlen, Rec *recs, uint64_t n_recs, uint64_t raw_len,
                           uint64_t *total_seq, uint64_t *total_seq_bytes, uint64_t *total_cig) {
    Rd h = { mp, mlen, 0, 0 };
    uint32_t clen[10];
    for (int j = 0; j < 10; j++) { uint64_t l = rd_varint(&h); if (l > mlen || l > 0x7FFFFFFFu) return -1; clen[j] = (uint32_t)l; }
    if (h.err) return -1;
    size_t off = h.pos;
    Rd c[10];
    for (int j = 0; j < 10; j++) {
        if (clen[j] > mlen - off) return -1;
        c[j] = (Rd){ mp + off, clen[j], 0, 0 };
        off += clen[j];
    }
    if (off != mlen) return -1;
    if (clen[2] != n_recs) return -1;
    int32_t prev_ref = 0, prev_pos = 0;
    for (uint64_t i = 0; i < n_recs; i++) {
        int64_t ref_id64 = (int64_t)prev_ref + unzigzag64(rd_varint(&c[0]));
        if (c[0].err || ref_id64 < -1 || ref_id64 > 2147483647LL) return -1;
        int32_t ref_id = (int32_t)ref_id64;
        int64_t dpos = unzigzag64(rd_varint(&c[1]));
        if (c[1].err) return -1;
        int64_t pos64 = (ref_id == prev_ref) ? (int64_t)prev_pos + dpos : dpos;
        if (pos64 < -1 || pos64 > 2147483647LL) return -1;
        uint8_t mapq = c[2].d[i]; c[2].pos++;
        uint64_t flag = rd_varint(&c[3]); if (c[3].err || flag > 65535) return -1;
        uint64_t l_seq = rd_varint(&c[4]); if (c[4].err || l_seq > raw_len) return -1;
        uint64_t n_cig = rd_varint(&c[5]); if (c[5].err || n_cig > 65535) return -1;
        int64_t nref = unzigzag64(rd_varint(&c[6])); if (c[6].err || nref < -1 || nref > 2147483647LL) return -1;
        int64_t npos = unzigzag64(rd_varint(&c[7])); if (c[7].err || npos < -1 || npos > 2147483647LL) return -1;
        int64_t tlen = unzigzag64(rd_varint(&c[8])); if (c[8].err || tlen < -2147483648LL || tlen > 2147483647LL) return -1;
        uint64_t ni = rd_varint(&c[9]); if (c[9].err) return -1;
        *total_seq += l_seq; if (*total_seq > raw_len) return -1;
        *total_seq_bytes += (l_seq + 1) / 2; if (*total_seq_bytes > raw_len) return -1;
        *total_cig += n_cig; if (*total_cig > raw_len / 4 + 1) return -1;
        Rec *rc = &recs[i];
        rc->ref_id = ref_id; rc->pos = (int32_t)pos64; rc->mapq = mapq; rc->flag = (uint16_t)flag; rc->l_seq = (uint32_t)l_seq;
        rc->n_cig = (uint16_t)n_cig; rc->nref = (int32_t)nref; rc->npos = (int32_t)npos; rc->tlen = (int32_t)tlen;
        rc->name_off = ni;
        prev_ref = ref_id; prev_pos = (int32_t)pos64;
    }
    for (int j = 0; j < 10; j++) if (c[j].err || c[j].pos != c[j].len) return -1;
    return 0;
}
typedef struct { uint8_t *p; size_t cap, nbits; } BitWr;
static int bw_init(BitWr *w, size_t maxbits) { w->cap = (maxbits + 7) / 8 + 8; w->p = (uint8_t*)calloc(w->cap, 1); w->nbits = 0; return w->p ? 0 : -1; }
static void bw_put(BitWr *w, uint32_t v, int nb) {
    for (int i = nb - 1; i >= 0; i--) {
        if ((w->nbits & 7) == 0) w->p[w->nbits >> 3] = 0;
        if ((v >> i) & 1) w->p[w->nbits >> 3] |= (uint8_t)(1u << (7 - (w->nbits & 7)));
        w->nbits++;
    }
}
typedef struct { const uint8_t *p; size_t len, bitpos; } BitRd;
static uint32_t br_get(BitRd *r, int nb) {
    uint32_t v = 0;
    for (int i = 0; i < nb; i++) {
        v <<= 1;
        if (r->bitpos < r->len * 8) v |= (r->p[r->bitpos >> 3] >> (7 - (r->bitpos & 7))) & 1;
        r->bitpos++;
    }
    return v;
}
static void uuid_to_bytes(const uint8_t *nm, uint8_t *u) {
    static const int pos[16] = {0,2,4,6, 9,11, 14,16, 19,21, 24,26,28,30,32,34};
    for (int i = 0; i < 16; i++) u[i] = (uint8_t)((hexval(nm[pos[i]]) << 4) | hexval(nm[pos[i]+1]));
}
static int names_decode_v5(const uint8_t *p, size_t len, uint64_t n_recs, uint64_t raw_len,
                           Buf *nb, uint32_t **name_off_out, uint16_t **name_len_out) {
    Rd nr = { p, len, 0, 0 };
    uint64_t n_names = rd_varint(&nr);
    if (nr.err || n_names > n_recs) return -1;
    if (nr.pos >= nr.len) return -1;
    uint8_t flags = nr.d[nr.pos++];
    if (flags & ~1) return -1;
    size_t kind_bytes = (size_t)((n_names + 7) / 8);
    if (kind_bytes > nr.len - nr.pos) return -1;
    const uint8_t *kindp = nr.d + nr.pos; nr.pos += kind_bytes;
    uint64_t n_kind0 = 0;
    for (uint64_t j = 0; j < n_names; j++) if (((kindp[j >> 3] >> (j & 7)) & 1) == 0) n_kind0++;
    int fixed = (flags & 1) != 0;
    int nbits = fixed ? 122 : 128;
    size_t ubytes = (size_t)((n_kind0 * (uint64_t)nbits + 7) / 8);
    if (ubytes > nr.len - nr.pos) return -1;
    const uint8_t *up = nr.d + nr.pos; nr.pos += ubytes;
    BitRd br = { up, ubytes, 0 };
    buf_init(nb, (size_t)n_names * 40 + 16);
    if (!nb->p) return -1;
    uint32_t *name_off = (uint32_t*)malloc(4 * (n_names + 1));
    uint16_t *name_len = (uint16_t*)malloc(2 * (n_names + 1));
    if (!name_off || !name_len) { free(name_off); free(name_len); buf_free(nb); return -1; }
    for (uint64_t j = 0; j < n_names; j++) {
        uint8_t kind = (kindp[j >> 3] >> (j & 7)) & 1;
        name_off[j] = (uint32_t)nb->len;
        if (kind == 0) {
            if (br.bitpos + (size_t)nbits > ubytes * 8) { free(name_off); free(name_len); buf_free(nb); return -1; }
            uint8_t u[16];
            for (int bi = 0; bi < 16; bi++) {
                if (fixed && bi == 6) u[bi] = (uint8_t)(0x40 | br_get(&br, 4));
                else if (fixed && bi == 8) u[bi] = (uint8_t)(0x80 | br_get(&br, 6));
                else u[bi] = (uint8_t)br_get(&br, 8);
            }
            name_len[j] = 36; push_uuid_str(nb, u);
        } else if (kind == 1) {
            uint64_t ln = rd_varint(&nr); if (nr.err || ln > 254 || nr.pos + ln > nr.len) { free(name_off); free(name_len); buf_free(nb); return -1; }
            name_len[j] = (uint16_t)ln; buf_putn(nb, nr.d + nr.pos, (size_t)ln); nr.pos += (size_t)ln;
        } else { free(name_off); free(name_len); buf_free(nb); return -1; }
        if (nb->len > raw_len) { free(name_off); free(name_len); buf_free(nb); return -1; }
    }
    if (nr.pos != nr.len) { free(name_off); free(name_len); buf_free(nb); return -1; }
    *name_off_out = name_off; *name_len_out = name_len;
    return 0;
}

// ---------- aux tag dictionary / schema ----------
#define K_NUM 0
#define K_NUM_SIGNED 1
#define K_FLOAT 2
#define K_CHAR 3
#define K_STR 4
#define K_HEX 5
#define K_ARR 6
#define K_MM 7
#define K_MD 8
#define K_ML 9
#define K_F5 10
#define K_ST 11
#define K_SA 12

typedef struct { uint8_t t0, t1, kind, mode; } TagDef;
typedef struct { uint32_t off; uint16_t len; } Schema;

// stream ids for aux
#define AUXS_MAX 256
typedef struct { uint16_t tag_id; uint8_t sub; Buf b; } AuxStream;
#define MM6_MAX_HEADERS 255
#define MM6_MAX_PARTS 16
typedef struct { uint32_t rec_local, aux_rel_off, len, prim; uint8_t nparts; uint8_t hlen[MM6_MAX_PARTS]; char hdr[MM6_MAX_PARTS][16]; uint32_t nnums[MM6_MAX_PARTS]; } MmDeferTok;
typedef struct { uint64_t out_off; uint32_t len, prim; uint8_t nparts; uint8_t hlen[MM6_MAX_PARTS]; char hdr[MM6_MAX_PARTS][16]; uint32_t nnums[MM6_MAX_PARTS]; } MmDeferEnt;
typedef struct { MmDeferEnt *e; int n, cap; } MmDeferList;
typedef struct { int nslots; MmDeferList *lists; } MmDeferCtx;
typedef struct { const uint8_t *raw; const Rec *recs; int n_recs; const int *rec_prim; } MmEncCtx;
typedef struct { uint32_t *v; uint32_t n, cap; } DsBuf;
typedef struct { uint8_t *raw; size_t len; uint32_t rec_base; } MmDeferBase;
typedef struct {
    TagDef tags[64]; int ntags;
    Schema schemas[256]; int nschemas;
    uint8_t *schema_blob; size_t schema_blob_len;
    AuxStream streams[AUXS_MAX]; int nstreams;
    Buf struct_stream;
    Buf mm_meta; Buf mm_exc;
    char mm_hdrs[256][16]; uint8_t mm_hlen[256]; int n_mm_hdrs;
    uint32_t mm_n_tokens;
    Buf ml1, mlx, ml2, ml_raw;
    Buf md_raw; Buf md_ref;
    Buf f5_nums; Buf f5_raw; Buf f5_prefixes;
    Buf st_vals; Buf st_raw;
    Buf sa_raw;
} AuxEnc;
static const MmEncCtx *g_mm_enc = NULL;
static AuxStream *aux_stream(AuxEnc *a, int tag_id, uint8_t sub) {
    for (int i = 0; i < a->nstreams; i++) if (a->streams[i].tag_id == tag_id && a->streams[i].sub == sub) return &a->streams[i];
    if (a->nstreams >= AUXS_MAX) return NULL;
    AuxStream *s = &a->streams[a->nstreams++];
    s->tag_id = (uint16_t)tag_id; s->sub = sub; buf_init(&s->b, 64);
    return s;
}
static int aux_find_tag(AuxEnc *a, uint8_t t0, uint8_t t1) {
    for (int i = 0; i < a->ntags; i++) if (a->tags[i].t0 == t0 && a->tags[i].t1 == t1) return i;
    return -1;
}
static int aux_add_tag(AuxEnc *a, uint8_t t0, uint8_t t1, uint8_t kind) {
    if (a->ntags >= 64) return -1;
    int id = a->ntags++;
    a->tags[id] = (TagDef){t0, t1, kind, 0};
    return id;
}
static int aux_find_schema(AuxEnc *a, const uint8_t *ids, int n) {
    for (int i = 0; i < a->nschemas; i++) {
        if (a->schemas[i].len == n && memcmp(a->schema_blob + a->schemas[i].off, ids, n) == 0) return i;
    }
    if (a->nschemas >= 256) return -1;
    size_t off = a->schema_blob_len;
    a->schema_blob = (uint8_t*)realloc(a->schema_blob, off + n);
    memcpy(a->schema_blob + off, ids, n);
    a->schema_blob_len = off + n;
    a->schemas[a->nschemas] = (Schema){(uint32_t)off, (uint16_t)n};
    return a->nschemas++;
}

// ---------- aux encode ----------
typedef struct { const uint8_t *name; uint32_t name_len; const uint8_t *md; uint32_t md_len; int rec_idx; } MdRef;
typedef struct { const uint8_t *name; uint32_t name_len; const uint8_t *val; uint32_t vlen; int rec_idx; } TagRef;
static inline uint8_t b2_comp_nib(uint8_t n) {
    static const uint8_t C[16] = {0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15};
    return C[n & 15];
}

static uint64_t gd_name_hash(const uint8_t *p, uint32_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (uint32_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; }
    return h;
}
static int compute_global_dedup(const uint8_t *raw, const Rec *recs, int n_recs, const uint32_t *cigs, DedupEnt **out, int *n_out) {
    int cap = 1; while (cap < n_recs * 2 + 4) cap <<= 1;
    int *ht = (int*)malloc(sizeof(int) * (size_t)cap);
    if (!ht) return -1;
    for (int i = 0; i < cap; i++) ht[i] = -1;
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        if ((r->flag & 0x900) || r->l_seq == 0) continue;
        const uint8_t *nm = raw + r->name_off; uint32_t nl = r->name_len;
        uint32_t slot = (uint32_t)(gd_name_hash(nm, nl) & (uint64_t)(cap - 1));
        for (;;) {
            int e = ht[slot];
            if (e < 0) { ht[slot] = i; break; }
            const Rec *er = &recs[e];
            if (er->name_len == nl && memcmp(raw + er->name_off, nm, nl) == 0) break;
            slot = (slot + 1) & (uint32_t)(cap - 1);
        }
    }
    DedupEnt *plan = NULL; int n = 0, capn = 0;
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        if (!(r->flag & 0x900) || r->l_seq == 0) continue;
        const uint8_t *nm = raw + r->name_off; uint32_t nl = r->name_len;
        uint32_t slot = (uint32_t)(gd_name_hash(nm, nl) & (uint64_t)(cap - 1));
        int p = -1;
        for (;;) {
            int e = ht[slot];
            if (e < 0) break;
            const Rec *er = &recs[e];
            if (er->name_len == nl && memcmp(raw + er->name_off, nm, nl) == 0) { p = e; break; }
            slot = (slot + 1) & (uint32_t)(cap - 1);
        }
        if (p < 0 || p == i) continue;
        const Rec *pr = &recs[p]; uint32_t Lp = pr->l_seq, Ls = r->l_seq;
        if (Ls > Lp) continue;
        uint32_t h = 0;
        for (int j = 0; j < r->n_cig; j++) { uint32_t c = cigs[r->cig_off + j]; if ((c & 15) == 5) h += c >> 4; else break; }
        if (h > Lp || Ls > Lp - h) continue;
        if (Ls & 1) { uint8_t last = raw[r->seq_off + (Ls - 1) / 2]; if ((last & 15) != 0) continue; }
        int rc = ((r->flag & 16) != 0) != ((pr->flag & 16) != 0);
        uint32_t off = rc ? (Lp - h - Ls) : h;
        int ok = 1;
        for (uint32_t t = 0; t < Ls && ok; t++) {
            uint8_t ni = (t & 1) ? (raw[r->seq_off + (t >> 1)] & 15) : (raw[r->seq_off + (t >> 1)] >> 4);
            uint32_t pt = rc ? (off + Ls - 1 - t) : (off + t);
            uint8_t np = (pt & 1) ? (raw[pr->seq_off + (pt >> 1)] & 15) : (raw[pr->seq_off + (pt >> 1)] >> 4);
            if (rc) np = b2_comp_nib(np);
            if (ni != np) ok = 0;
        }
        if (!ok) continue;
        int qm = 1;
        for (uint32_t t = 0; t < Ls; t++) {
            uint32_t pt = rc ? (off + Ls - 1 - t) : (off + t);
            if (raw[r->qual_off + t] != raw[pr->qual_off + pt]) { qm = 0; break; }
        }
        if (n >= capn) { capn = capn ? capn * 2 : 64; plan = (DedupEnt*)realloc(plan, sizeof(DedupEnt) * (size_t)capn); }
        plan[n++] = (DedupEnt){(uint32_t)i, (uint32_t)p, off, (uint8_t)((rc ? 1 : 0) | (qm ? 2 : 0))};
    }
    free(ht); *out = plan; *n_out = n;
    return 0;
}

static void pack_stream(Buf *out, const uint8_t *src, size_t n) {
    Buf c; buf_init(&c, 1024);
    if (!g_aux_raw && n > 0 && zstd_comp(src, n, &c, ZSTD_LEVEL) == 0 && c.len < n) {
        buf_put_u32(out, (uint32_t)n); buf_put_u32(out, (uint32_t)c.len); buf_put(out, 1);
        buf_putn(out, c.p, c.len);
    } else {
        buf_put_u32(out, (uint32_t)n); buf_put_u32(out, (uint32_t)n); buf_put(out, 0);
        buf_putn(out, src, n);
    }
    buf_free(&c);
}
static int unpack_stream(const uint8_t *sec, size_t sec_len, size_t *pos, Buf *dst) {
    if (*pos + 9 > sec_len) return -1;
    uint32_t raw = rd_u32(sec, *pos), comp = rd_u32(sec, *pos + 4); uint8_t method = sec[*pos + 8]; *pos += 9;
    if (*pos + comp > sec_len) return -1;
    if (method == 1) {
        buf_reserve(dst, raw); if (!dst->p) return -1; dst->len = raw;
        if (ZSTD_decompress(dst->p, raw, sec + *pos, comp) != raw) return -1;
    } else if (method == 0) {
        if (comp != raw) return -1;
        dst->len = 0; buf_putn(dst, sec + *pos, raw);
    } else return -1;
    *pos += comp;
    return 0;
}

static inline uint8_t mm_orig_base(const uint8_t *seq, uint32_t L, int rev, uint32_t idx) {
    uint32_t oi = rev ? (L - 1 - idx) : idx;
    uint8_t b = (oi & 1) ? (seq[oi >> 1] & 15) : (seq[oi >> 1] >> 4);
    return rev ? b2_comp_nib(b) : b;
}
static int mm_pred_deltas(const uint8_t *seq, uint32_t L, int rev, DsBuf *db) {
    db->n = 0;
    if (L == 0) return 0;
    uint32_t unmod = 0;
    for (uint32_t i = 0; i < L; i++) {
        uint8_t b = mm_orig_base(seq, L, rev, i);
        if (b == 2) {
            uint8_t nb = (i + 1 < L) ? mm_orig_base(seq, L, rev, i + 1) : 0;
            if (nb == 4) {
                if (db->n >= db->cap) {
                    uint32_t nc = db->cap ? db->cap * 2 : 1024;
                    while (nc <= db->n) nc *= 2;
                    uint32_t *nv = (uint32_t*)realloc(db->v, sizeof(uint32_t) * nc);
                    if (!nv) return -1;
                    db->v = nv; db->cap = nc;
                }
                db->v[db->n++] = unmod; unmod = 0;
            } else unmod++;
        }
    }
    if (L >= 2 && mm_orig_base(seq, L, rev, L - 2) == 2 && mm_orig_base(seq, L, rev, L - 1) == 4 && db->n > 0) db->n--;
    return 0;
}
static int mm_hdr_add(AuxEnc *a, const uint8_t *h, int len) {
    for (int i = 0; i < a->n_mm_hdrs; i++) if (a->mm_hlen[i] == (uint8_t)len && memcmp(a->mm_hdrs[i], h, (size_t)len) == 0) return i;
    if (a->n_mm_hdrs >= MM6_MAX_HEADERS) return -1;
    int id = a->n_mm_hdrs++;
    memcpy(a->mm_hdrs[id], h, (size_t)len); a->mm_hdrs[id][len] = 0; a->mm_hlen[id] = (uint8_t)len;
    return id;
}
static int mm_check_predict(const uint8_t *s, uint32_t sl, const uint32_t *ds, uint32_t nds,
                            AuxEnc *a, int *out_nparts, uint8_t *out_ids) {
    if (sl < 2 || s[sl - 1] != ';') return 0;
    int nparts = 0;
    uint32_t hp[MM6_MAX_PARTS], hl[MM6_MAX_PARTS];
    uint32_t p = 0;
    while (p < sl) {
        uint32_t e = p; while (e < sl && s[e] != ';') e++;
        if (e >= sl || e == p) return 0;
        uint32_t c = p; while (c < e && s[c] != ',') c++;
        uint32_t hlen = c - p;
        if (hlen < 1 || hlen > 15) return 0;
        if (c == e) {
            if (nds != 0) return 0;
        } else {
            if (nds == 0 || c + 1 >= e) return 0;
            uint32_t q = c + 1, k = 0;
            for (;;) {
                if (q >= e) return 0;
                uint32_t d0 = q; uint64_t v = 0;
                while (q < e && s[q] != ',') {
                    if (s[q] < '0' || s[q] > '9') return 0;
                    v = v * 10 + (uint64_t)(s[q] - '0');
                    if (v > 2000000000ULL) return 0;
                    q++;
                }
                if (q == d0) return 0;
                if (q - d0 > 1 && s[d0] == '0') return 0;
                if (k >= nds || (uint32_t)v != ds[k]) return 0;
                k++;
                if (q < e) { if (s[q] != ',') return 0; q++; } else break;
            }
            if (k != nds) return 0;
        }
        if (nparts >= MM6_MAX_PARTS) return 0;
        hp[nparts] = p; hl[nparts] = hlen; nparts++;
        p = e + 1;
    }
    if (nparts <= 0) return 0;
    for (int pi = 0; pi < nparts; pi++) {
        int id = mm_hdr_add(a, s + hp[pi], (int)hl[pi]);
        if (id < 0) return 0;
        out_ids[pi] = (uint8_t)id;
    }
    *out_nparts = nparts;
    return 1;
}
static int build_mm_rec_prim(const uint8_t *raw, const Rec *recs, int n_recs, int *out) {
    int cap = 1; while (cap < n_recs * 2 + 4) cap <<= 1;
    int *ht = (int*)malloc(sizeof(int) * (size_t)cap);
    if (!ht) return -1;
    for (int i = 0; i < cap; i++) ht[i] = -1;
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        if ((r->flag & 0x900) || r->l_seq == 0) continue;
        const uint8_t *nm = raw + r->name_off; uint32_t nl = r->name_len;
        uint32_t slot = (uint32_t)(gd_name_hash(nm, nl) & (uint64_t)(cap - 1));
        for (;;) {
            int e = ht[slot];
            if (e < 0) { ht[slot] = i; break; }
            const Rec *er = &recs[e];
            if (er->name_len == nl && memcmp(raw + er->name_off, nm, nl) == 0) { ht[slot] = i; break; }
            slot = (slot + 1) & (uint32_t)(cap - 1);
        }
    }
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        const uint8_t *nm = raw + r->name_off; uint32_t nl = r->name_len;
        uint32_t slot = (uint32_t)(gd_name_hash(nm, nl) & (uint64_t)(cap - 1));
        int pr = -1;
        for (;;) {
            int e = ht[slot];
            if (e < 0) break;
            const Rec *er = &recs[e];
            if (er->name_len == nl && memcmp(raw + er->name_off, nm, nl) == 0) { pr = e; break; }
            slot = (slot + 1) & (uint32_t)(cap - 1);
        }
        out[i] = pr;
    }
    free(ht);
    return 0;
}
static void mm_defer_ctx_init(MmDeferCtx *ctx, int nslots) {
    ctx->nslots = nslots;
    ctx->lists = (MmDeferList*)calloc((size_t)(nslots > 0 ? nslots : 1), sizeof(MmDeferList));
}
static void mm_defer_ctx_free(MmDeferCtx *ctx) {
    if (ctx->lists) {
        for (int i = 0; i < ctx->nslots; i++) free(ctx->lists[i].e);
        free(ctx->lists);
    }
    ctx->lists = NULL; ctx->nslots = 0;
}
static int mm_defer_push(MmDeferList *dl, const MmDeferEnt *e) {
    if (dl->n >= dl->cap) {
        int nc = dl->cap ? dl->cap * 2 : 64;
        MmDeferEnt *ne = (MmDeferEnt*)realloc(dl->e, sizeof(MmDeferEnt) * (size_t)nc);
        if (!ne) return -1;
        dl->e = ne; dl->cap = nc;
    }
    dl->e[dl->n++] = *e;
    return 0;
}
static int mm_apply_deferred(MmDeferCtx *ctx, MmDeferBase *bases, int nbases) {
    if (!ctx || ctx->nslots <= 0) return 0;
    int total = 0;
    for (int i = 0; i < ctx->nslots; i++) total += ctx->lists[i].n;
    if (total == 0) return 0;
    if (nbases <= 0) return -1;
    Rec **recs = (Rec**)calloc((size_t)nbases, sizeof(Rec*));
    uint32_t **cigs = (uint32_t**)calloc((size_t)nbases, sizeof(uint32_t*));
    int *nrecs = (int*)calloc((size_t)nbases, sizeof(int));
    int *parsed = (int*)calloc((size_t)nbases, sizeof(int));
    DsBuf dsb; memset(&dsb, 0, sizeof(dsb));
    Buf str; buf_init(&str, 1024);
    int rc = -1;
    if (!recs || !cigs || !nrecs || !parsed) goto done;
    for (int sl = 0; sl < ctx->nslots; sl++) {
        MmDeferList *dl = &ctx->lists[sl];
        if (dl->n == 0) continue;
        if (sl >= nbases) goto done;
        for (int j = 0; j < dl->n; j++) {
            MmDeferEnt *e = &dl->e[j];
            if (e->nparts < 1 || e->nparts > MM6_MAX_PARTS) goto done;
            int bi = -1;
            for (int k = 0; k < nbases; k++) {
                if (!parsed[k]) {
                    uint32_t ncig_tmp = 0;
                    uint64_t hdr = b2_bam_header_len(bases[k].raw, bases[k].len);
                    int nr = b2_parse_records(bases[k].raw, bases[k].len, hdr, &recs[k], &cigs[k], &ncig_tmp);
                    if (nr < 0) goto done;
                    nrecs[k] = nr; parsed[k] = 1;
                }
                if (e->prim >= bases[k].rec_base && (uint64_t)e->prim < (uint64_t)bases[k].rec_base + (uint64_t)nrecs[k]) { bi = k; break; }
            }
            if (bi < 0) goto done;
            Rec *pr = &recs[bi][e->prim - bases[bi].rec_base];
            if ((pr->flag & 0x900) != 0 || pr->l_seq == 0) goto done;
            if (mm_pred_deltas(bases[bi].raw + pr->seq_off, pr->l_seq, (pr->flag & 16) != 0, &dsb) != 0) goto done;
            str.len = 0;
            for (int pi = 0; pi < e->nparts; pi++) {
                int hl = e->hlen[pi];
                if (hl < 1 || hl > 15 || e->nnums[pi] != dsb.n) goto done;
                buf_putn(&str, e->hdr[pi], (size_t)hl);
                if (dsb.n > 0) {
                    buf_put(&str, ',');
                    for (uint32_t k = 0; k < dsb.n; k++) { if (k) buf_put(&str, ','); buf_put_dec(&str, dsb.v[k]); }
                }
                buf_put(&str, ';');
            }
            if (str.len != e->len) goto done;
            if (e->out_off > bases[sl].len || e->len > bases[sl].len - e->out_off) goto done;
            memcpy(bases[sl].raw + e->out_off, str.p, str.len);
        }
    }
    rc = 0;
done:
    if (recs) for (int k = 0; k < nbases; k++) { if (parsed && parsed[k]) { free(recs[k]); free(cigs[k]); } }
    free(recs); free(cigs); free(nrecs); free(parsed);
    free(dsb.v); buf_free(&str);
    return rc;
}

static int aux_encode_block(const uint8_t *raw, const Rec *recs, int n_recs, const uint32_t *cigs,
                            const RefData *ref, const uint8_t *seq_nib, uint64_t seq_nib_len,
                            const uint8_t *md_force, int rec_base, const uint8_t *is_dedup, const MmEncCtx *mm_enc,
                            Buf *out_mm, Buf *out_md, Buf *out_ml, Buf *out_rest, Buf *out_struct) {
    AuxEnc a; memset(&a, 0, sizeof(a));
    buf_init(&a.struct_stream, 1024);
    buf_init(&a.mm_meta, 1<<16); buf_init(&a.mm_exc, 1024);
    buf_init(&a.ml1, 1<<16); buf_init(&a.mlx, 1024); buf_init(&a.ml2, 1<<16); buf_init(&a.ml_raw, 1024);
    buf_init(&a.md_raw, 1024); buf_init(&a.md_ref, 1024);
    buf_init(&a.f5_nums, 1024); buf_init(&a.f5_raw, 1024); buf_init(&a.f5_prefixes, 256);
    buf_init(&a.st_vals, 1024); buf_init(&a.st_raw, 1024);
    buf_init(&a.sa_raw, 1024);
    char f5_prefixes[16][256]; int f5_prefix_lens[16]; int n_f5_prefixes = 0;
    DsBuf mm_dsb; memset(&mm_dsb, 0, sizeof(mm_dsb));
    // pass 1: collect tags, kinds, occurrence counts
    int tag_max_occ[64]; memset(tag_max_occ, 0, sizeof(tag_max_occ));
    uint8_t need_typ[64]; memset(need_typ, 0, sizeof(need_typ));
    Tok toks[128];
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        int nt = parse_aux_tokens(raw + r->aux_off, r->aux_len, toks, 128);
        if (nt < 0) nt = 0;
        int occ[64]; memset(occ, 0, sizeof(occ));
        for (int j = 0; j < nt; j++) {
            Tok *t = &toks[j];
            int id = aux_find_tag(&a, t->tag0, t->tag1);
            uint8_t kind;
            if (t->tag0 == 'M' && t->tag1 == 'M') kind = K_MM;
            else if (t->tag0 == 'M' && t->tag1 == 'D') kind = K_MD;
            else if (t->tag0 == 'M' && t->tag1 == 'L') kind = K_ML;
            else if (t->tag0 == 'f' && t->tag1 == '5') kind = K_F5;
            else if (t->tag0 == 's' && t->tag1 == 't') kind = K_ST;
            else if (t->tag0 == 'S' && t->tag1 == 'A') kind = K_SA;
            else if (t->typ == 'A') kind = K_CHAR;
            else if (t->typ == 'f') kind = K_FLOAT;
            else if (t->typ == 'Z') kind = K_STR;
            else if (t->typ == 'H') kind = K_HEX;
            else if (t->typ == 'B') kind = K_ARR;
            else if (t->typ == 'c' || t->typ == 's' || t->typ == 'i') kind = K_NUM_SIGNED;
            else kind = K_NUM;
            if (id < 0) id = aux_add_tag(&a, t->tag0, t->tag1, kind);
            else if (kind == K_NUM_SIGNED && a.tags[id].kind == K_NUM) a.tags[id].kind = K_NUM_SIGNED;
            if (id < 0) return -1;
            if ((kind == K_NUM || kind == K_NUM_SIGNED) && derive_num_type(tok_num_val(t)) != t->typ) need_typ[id] = 1;
            occ[id]++;
        }
        for (int id = 0; id < a.ntags; id++) if (occ[id] > tag_max_occ[id]) tag_max_occ[id] = occ[id];
    }
    for (int id = 0; id < a.ntags; id++) {
        uint8_t k = a.tags[id].kind;
        if ((k == K_NUM || k == K_NUM_SIGNED) && tag_max_occ[id] == 2) a.tags[id].mode = 1;
        if (need_typ[id]) a.tags[id].mode |= 2;
    }
    // pass 2: encode
    MdRef *md_refs = (MdRef*)malloc(sizeof(MdRef) * (n_recs + 1)); int n_md_refs = 0;
    TagRef *ml_refs = (TagRef*)malloc(sizeof(TagRef) * (n_recs + 1)); int n_ml_refs = 0;
    Buf md_calc; buf_init(&md_calc, 1024);
    uint8_t *md_strs = NULL; size_t md_strs_len = 0, md_strs_cap = 0;
    uint8_t *md_off = (uint8_t*)calloc(n_recs + 1, 4); // offset into md_strs per record (0 = none)
    uint32_t *md_len_arr = (uint32_t*)calloc(n_recs + 1, 4);
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        int nt = parse_aux_tokens(raw + r->aux_off, r->aux_len, toks, 128);
        if (nt < 0) nt = 0;
        uint8_t ids[128];
        for (int j = 0; j < nt; j++) { int tid = aux_find_tag(&a, toks[j].tag0, toks[j].tag1); if (tid < 0) return -1; ids[j] = (uint8_t)tid; }
        int sid = aux_find_schema(&a, ids, nt);
        buf_put_varint(&a.struct_stream, (uint64_t)sid);
        int occ_seen[64]; memset(occ_seen, 0, sizeof(occ_seen));
        int64_t first_val[64]; memset(first_val, 0, sizeof(first_val));
        int mm_ndeltas[4]; int n_mm_toks = 0;
        for (int j = 0; j < nt; j++) {
            Tok *t = &toks[j];
            int id = ids[j]; TagDef *td = &a.tags[id]; uint8_t kind = td->kind;
            int oc = occ_seen[id]++;
            if (kind == K_NUM || kind == K_NUM_SIGNED) {
                int64_t val = tok_num_val(t);
                if ((td->mode & 1) && oc == 1) {
                    AuxStream *s = aux_stream(&a, id, 1);
                    buf_put_varint(&s->b, zigzag64(val - first_val[id]));
                    if (td->mode & 2) { AuxStream *s0 = aux_stream(&a, id, 0); buf_put(&s0->b, t->typ); }
                } else {
                    AuxStream *s = aux_stream(&a, id, 0);
                    buf_put_varint(&s->b, kind == K_NUM_SIGNED ? zigzag64(val) : (uint64_t)val);
                    if (td->mode & 2) buf_put(&s->b, t->typ);
                }
                if (oc == 0) first_val[id] = val;
            } else if (kind == K_FLOAT || kind == K_CHAR) {
                AuxStream *s = aux_stream(&a, id, 0);
                buf_putn(&s->b, t->val, t->vlen);
            } else if (kind == K_STR || kind == K_HEX) {
                buf_put_varint(&a.struct_stream, t->vlen);
                AuxStream *s = aux_stream(&a, id, 0);
                buf_putn(&s->b, t->val, t->vlen);
            } else if (kind == K_ARR) {
                buf_put(&a.struct_stream, t->val[0]);
                buf_put_varint(&a.struct_stream, rd_u32(t->val, 1));
                AuxStream *s = aux_stream(&a, id, 0);
                buf_putn(&s->b, t->val + 5, t->vlen - 5);
            } else if (kind == K_MM) {
                const uint8_t *s = t->val; uint32_t sl = t->vlen;
                int hl = (r->n_cig > 0 && (cigs[r->cig_off] & 15) == 5);
                int ht = (r->n_cig > 0 && (cigs[r->cig_off + r->n_cig - 1] & 15) == 5);
                int need_prim = (r->l_seq == 0) || hl || ht || (is_dedup && is_dedup[i]);
                const uint8_t *src_seq = NULL; uint32_t src_L = 0; int src_rev = 0; int prim_global = -1;
                if (!need_prim) {
                    src_seq = raw + r->seq_off; src_L = r->l_seq; src_rev = (r->flag & 16) != 0;
                } else if (mm_enc && rec_base + i >= 0 && rec_base + i < mm_enc->n_recs) {
                    int p = mm_enc->rec_prim[rec_base + i];
                    if (p >= 0 && p < mm_enc->n_recs) {
                        const Rec *pr = &mm_enc->recs[p];
                        src_seq = mm_enc->raw + pr->seq_off; src_L = pr->l_seq; src_rev = (pr->flag & 16) != 0;
                        prim_global = p;
                    }
                }
                int nparts = 0; uint8_t hids[MM6_MAX_PARTS];
                int ok = 0;
                if (src_seq && src_L > 0) {
                    if (mm_pred_deltas(src_seq, src_L, src_rev, &mm_dsb) != 0) return -1;
                    ok = mm_check_predict(s, sl, mm_dsb.v, mm_dsb.n, &a, &nparts, hids);
                }
                if (ok && need_prim && prim_global < 0) ok = 0;
                if (ok) {
                    uint8_t kindv = need_prim ? 2 : 0;
                    buf_put(&a.mm_meta, kindv);
                    buf_put(&a.mm_meta, (uint8_t)nparts);
                    for (int pi = 0; pi < nparts; pi++) buf_put(&a.mm_meta, hids[pi]);
                    if (kindv == 2) {
                        buf_put_varint(&a.mm_meta, (uint64_t)sl);
                        for (int pi = 0; pi < nparts; pi++) buf_put_varint(&a.mm_meta, (uint64_t)mm_dsb.n);
                        buf_put_varint(&a.mm_meta, (uint64_t)prim_global);
                    }
                    int nd = (mm_dsb.n >= 2) ? (int)mm_dsb.n - 1 : 0;
                    for (int pi = 0; pi < nparts; pi++) { if (n_mm_toks < 4) mm_ndeltas[n_mm_toks] = nd; n_mm_toks++; }
                } else {
                    buf_put(&a.mm_meta, 1);
                    buf_put_varint(&a.mm_exc, (uint64_t)sl);
                    buf_putn(&a.mm_exc, s, sl);
                    uint32_t p2 = 0;
                    while (p2 < sl && n_mm_toks < 4) {
                        uint32_t e = p2; while (e < sl && s[e] != ';') e++;
                        int commas = 0; for (uint32_t k = p2; k < e; k++) if (s[k] == ',') commas++;
                        mm_ndeltas[n_mm_toks++] = commas >= 2 ? commas - 1 : 0;
                        p2 = e + 1;
                    }
                }
                a.mm_n_tokens++;
            } else if (kind == K_ML) {
                uint8_t st = t->val[0]; uint32_t cnt = rd_u32(t->val, 1);
                const uint8_t *data = t->val + 5; uint32_t dlen = t->vlen - 5;
                int ml_dup_ref = -1;
                if (oc == 0) {
                    for (int k = n_ml_refs - 1; k >= 0; k--) {
                        if (ml_refs[k].name_len == r->name_len && memcmp(ml_refs[k].name, raw + r->name_off, r->name_len) == 0 && ml_refs[k].vlen == t->vlen && memcmp(ml_refs[k].val, t->val, t->vlen) == 0) { ml_dup_ref = ml_refs[k].rec_idx; break; }
                    }
                }
                if (ml_dup_ref >= 0) {
                    buf_put(&a.struct_stream, 2);
                    buf_put_varint(&a.struct_stream, (uint64_t)(i - ml_dup_ref));
                } else {
                int ok = (st == 'C' && cnt == dlen && n_mm_toks == 2 && cnt == (uint32_t)(mm_ndeltas[0] + mm_ndeltas[1] + 2));
                if (ok) {
                    buf_put(&a.struct_stream, 0);
                    int n1 = mm_ndeltas[0], n2 = mm_ndeltas[1];
                    buf_putn(&a.ml1, data, n1);
                    buf_putn(&a.mlx, data + n1, 2);
                    buf_putn(&a.ml2, data + n1 + 2, n2);
                } else {
                    buf_put(&a.struct_stream, 1);
                    buf_put(&a.struct_stream, st);
                    buf_put_varint(&a.struct_stream, cnt);
                    buf_putn(&a.ml_raw, data, dlen);
                }
                if (oc == 0) { ml_refs[n_ml_refs++] = (TagRef){ raw + r->name_off, r->name_len, t->val, t->vlen, i }; }
                }
            } else if (kind == K_MD) {
                // reconstruct
                int ok = 0;
                if (!(md_force && md_force[i]) && r->l_seq > 0 && r->pos >= 0 && ref && r->ref_id >= 0 && (uint32_t)r->ref_id < ref->n_map) {
                    uint16_t c = ref->ref_map[r->ref_id];
                    if (c != 0xFFFF && c < ref->n_ref) {
                        const uint8_t *rs = ref->seq + ref->seq_off[c]; uint64_t rlen = ref->seq_len_arr[c];
                        if (build_md(cigs + r->cig_off, r->n_cig, seq_nib, r->seq_off, r->l_seq, rs, rlen, r->pos, &md_calc)) {
                            if (md_calc.len == t->vlen && memcmp(md_calc.p, t->val, t->vlen) == 0) ok = 1;
                        }
                    }
                }
                if (ok) {
                    buf_put(&a.struct_stream, 0);
                } else {
                    // look for earlier same-name same-MD record
                    const uint8_t *nm = raw + r->name_off; uint32_t nml = r->name_len;
                    int found = -1;
                    for (int k = n_md_refs - 1; k >= 0; k--) {
                        if (md_refs[k].name_len == nml && memcmp(md_refs[k].name, nm, nml) == 0 && md_refs[k].md_len == t->vlen && memcmp(md_refs[k].md, t->val, t->vlen) == 0) { found = md_refs[k].rec_idx; break; }
                    }
                    if (found >= 0) {
                        buf_put(&a.struct_stream, 1);
                        buf_put_varint(&a.struct_stream, (uint64_t)(i - found));
                    } else {
                        buf_put(&a.struct_stream, 2);
                        buf_put_varint(&a.struct_stream, t->vlen);
                        buf_putn(&a.md_raw, t->val, t->vlen);
                    }
                }
                md_refs[n_md_refs++] = (MdRef){raw + r->name_off, r->name_len, t->val, t->vlen, i};
            } else if (kind == K_F5) {
                const uint8_t *s = t->val; uint32_t sl = t->vlen;
                int ok = 0; uint32_t num = 0; uint32_t plen = 0;
                if (sl > 5 && memcmp(s + sl - 5, ".pod5", 5) == 0) {
                    uint32_t e = sl - 5; uint32_t d0 = e;
                    while (d0 > 0 && s[d0-1] >= '0' && s[d0-1] <= '9') d0--;
                    if (d0 < e && e - d0 <= 9 && d0 <= 255) {
                        uint64_t v = 0; for (uint32_t k = d0; k < e; k++) v = v * 10 + (s[k] - '0');
                        num = (uint32_t)v; plen = d0; ok = 1;
                    }
                }
                if (ok) {
                    int pid = -1;
                    for (int k = 0; k < n_f5_prefixes; k++) if (f5_prefix_lens[k] == (int)plen && memcmp(f5_prefixes[k], s, plen) == 0) { pid = k; break; }
                    if (pid < 0 && n_f5_prefixes < 16) { memcpy(f5_prefixes[n_f5_prefixes], s, plen); f5_prefix_lens[n_f5_prefixes] = (int)plen; pid = n_f5_prefixes++; }
                    if (pid >= 0) {
                        buf_put(&a.struct_stream, 0);
                        buf_put(&a.struct_stream, (uint8_t)pid);
                        buf_put_varint(&a.f5_nums, num);
                    } else ok = 0;
                }
                if (!ok) {
                    buf_put(&a.struct_stream, 1);
                    buf_put_varint(&a.struct_stream, sl);
                    buf_putn(&a.f5_raw, s, sl);
                }
            } else if (kind == K_ST) {
                const uint8_t *s = t->val; uint32_t sl = t->vlen;
                int ok = 0; int64_t day = 0; uint64_t tod_ms = 0; int flen = 0;
                // YYYY-MM-DDTHH:MM:SS.<1-3 digits>+00:00
                if (sl >= 20 + 6 + 2 && s[4] == '-' && s[7] == '-' && s[10] == 'T' && s[13] == ':' && s[16] == ':' && s[19] == '.' && memcmp(s + sl - 6, "+00:00", 6) == 0) {
                    int digits_ok = 1;
                    for (int k = 0; k < 19; k++) if (k != 4 && k != 7 && k != 10 && k != 13 && k != 16 && (s[k] < '0' || s[k] > '9')) digits_ok = 0;
                    int y = (s[0]-'0')*1000 + (s[1]-'0')*100 + (s[2]-'0')*10 + (s[3]-'0');
                    int mo = (s[5]-'0')*10 + (s[6]-'0'), d = (s[8]-'0')*10 + (s[9]-'0');
                    int hh = (s[11]-'0')*10 + (s[12]-'0'), mi = (s[14]-'0')*10 + (s[15]-'0'), ss = (s[17]-'0')*10 + (s[18]-'0');
                    uint32_t f0 = 20, f1 = sl - 6; flen = (int)(f1 - f0);
                    if (digits_ok && flen >= 1 && flen <= 3 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && hh < 24 && mi < 60 && ss < 60) {
                        int fv = 0; int fok = 1;
                        for (uint32_t k = f0; k < f1; k++) { if (s[k] < '0' || s[k] > '9') fok = 0; fv = fv * 10 + (s[k] - '0'); }
                        if (fok) {
                            // days since 1970-01-01 (civil algorithm)
                            int yy = y - (mo <= 2); int era = (yy >= 0 ? yy : yy - 399) / 400; int yoe = yy - era * 400;
                            int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1; int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
                            day = (int64_t)era * 146097 + doe - 719468;
                            int ms = fv; if (flen == 1) ms *= 100; else if (flen == 2) ms *= 10;
                            tod_ms = (uint64_t)(hh * 3600 + mi * 60 + ss) * 1000 + ms;
                            ok = 1;
                        }
                    }
                }
                if (ok) {
                    buf_put(&a.struct_stream, 0);
                    buf_put_varint(&a.st_vals, zigzag64(day));
                    buf_put_varint(&a.st_vals, (tod_ms << 2) | (uint64_t)(flen - 1));
                } else {
                    buf_put(&a.struct_stream, 1);
                    buf_put_varint(&a.struct_stream, sl);
                    buf_putn(&a.st_raw, s, sl);
                }
            } else if (kind == K_SA) {
                buf_put_varint(&a.struct_stream, t->vlen);
                buf_putn(&a.sa_raw, t->val, t->vlen);
            }
        }
    }
    // ---- assemble AUX_STRUCT ----
    {
        Buf raw_s; buf_init(&raw_s, 4096);
        buf_put(&raw_s, (uint8_t)a.ntags);
        for (int i = 0; i < a.ntags; i++) { buf_put(&raw_s, a.tags[i].t0); buf_put(&raw_s, a.tags[i].t1); buf_put(&raw_s, a.tags[i].kind); buf_put(&raw_s, a.tags[i].mode); }
        buf_put_u16(&raw_s, (uint16_t)a.nschemas);
        for (int i = 0; i < a.nschemas; i++) {
            buf_put(&raw_s, (uint8_t)a.schemas[i].len);
            buf_putn(&raw_s, a.schema_blob + a.schemas[i].off, a.schemas[i].len);
        }
        buf_putn(&raw_s, a.struct_stream.p, a.struct_stream.len);
        pack_stream(out_struct, raw_s.p, raw_s.len);
        buf_free(&raw_s);
    }
    // ---- assemble AUX_MM (v6 predict-from-SEQ) ----
    {
        Buf raw_m; buf_init(&raw_m, 4096);
        buf_put(&raw_m, 'M'); buf_put(&raw_m, 'M'); buf_put(&raw_m, '6'); buf_put(&raw_m, 1);
        buf_put_u16(&raw_m, (uint16_t)a.n_mm_hdrs);
        for (int i = 0; i < a.n_mm_hdrs; i++) { buf_put(&raw_m, a.mm_hlen[i]); buf_putn(&raw_m, a.mm_hdrs[i], a.mm_hlen[i]); }
        buf_put_u32(&raw_m, a.mm_n_tokens);
        buf_put_u32(&raw_m, (uint32_t)a.mm_meta.len); buf_putn(&raw_m, a.mm_meta.p, a.mm_meta.len);
        buf_put_u32(&raw_m, (uint32_t)a.mm_exc.len); buf_putn(&raw_m, a.mm_exc.p, a.mm_exc.len);
        buf_putn(out_mm, raw_m.p, raw_m.len);
        buf_free(&raw_m);
    }
    // ---- assemble AUX_ML ----
    {
        Buf raw_l; buf_init(&raw_l, 4096);
        pack_stream(&raw_l, a.ml1.p, a.ml1.len);
        pack_stream(&raw_l, a.mlx.p, a.mlx.len);
        pack_stream(&raw_l, a.ml2.p, a.ml2.len);
        pack_stream(&raw_l, a.ml_raw.p, a.ml_raw.len);
        buf_putn(out_ml, raw_l.p, raw_l.len);
        buf_free(&raw_l);
    }
    // ---- assemble AUX_MD ----
    {
        pack_stream(out_md, a.md_raw.p, a.md_raw.len);
    }
    // ---- assemble AUX_REST ----
    {
        // add special streams: f5 prefix table as stream (tag 0xFFFE, sub 0); f5 nums/raw, st vals/raw, sa raw
        int f5_id = aux_find_tag(&a, 'f', '5'); int st_id = aux_find_tag(&a, 's', 't'); int sa_id = aux_find_tag(&a, 'S', 'A');
        if (f5_id >= 0) { AuxStream *s = aux_stream(&a, f5_id, 0); buf_putn(&s->b, a.f5_nums.p, a.f5_nums.len); s = aux_stream(&a, f5_id, 1); buf_putn(&s->b, a.f5_raw.p, a.f5_raw.len); }
        if (st_id >= 0) { AuxStream *s = aux_stream(&a, st_id, 0); buf_putn(&s->b, a.st_vals.p, a.st_vals.len); s = aux_stream(&a, st_id, 1); buf_putn(&s->b, a.st_raw.p, a.st_raw.len); }
        if (sa_id >= 0) { AuxStream *s = aux_stream(&a, sa_id, 0); buf_putn(&s->b, a.sa_raw.p, a.sa_raw.len); }
        Buf raw_r; buf_init(&raw_r, 4096);
        buf_put(&raw_r, (uint8_t)n_f5_prefixes);
        for (int i = 0; i < n_f5_prefixes; i++) { buf_put(&raw_r, (uint8_t)f5_prefix_lens[i]); buf_putn(&raw_r, f5_prefixes[i], f5_prefix_lens[i]); }
        buf_put_u16(&raw_r, (uint16_t)a.nstreams);
        // compress each stream
        Buf comp; buf_init(&comp, 4096);
        uint32_t *clens = (uint32_t*)malloc(4 * (a.nstreams + 1));
        uint8_t *methods = (uint8_t*)malloc(a.nstreams + 1);
        for (int i = 0; i < a.nstreams; i++) {
            AuxStream *s = &a.streams[i];
            if (s->b.len == 0) { clens[i] = 0; methods[i] = 0; continue; }
            comp.len = 0;
            if (!g_aux_raw && zstd_comp(s->b.p, s->b.len, &comp, ZSTD_LEVEL) == 0 && comp.len < s->b.len) { clens[i] = (uint32_t)comp.len; methods[i] = 1; }
            else { clens[i] = (uint32_t)s->b.len; methods[i] = 0; }
        }
        for (int i = 0; i < a.nstreams; i++) {
            AuxStream *s = &a.streams[i];
            buf_put_u16(&raw_r, s->tag_id); buf_put(&raw_r, s->sub); buf_put(&raw_r, methods[i]);
            buf_put_u32(&raw_r, (uint32_t)s->b.len); buf_put_u32(&raw_r, clens[i]);
        }
        for (int i = 0; i < a.nstreams; i++) {
            AuxStream *s = &a.streams[i];
            if (clens[i] == 0) continue;
            if (methods[i] == 1) { comp.len = 0; zstd_comp(s->b.p, s->b.len, &comp, ZSTD_LEVEL); buf_putn(&raw_r, comp.p, comp.len); }
            else buf_putn(&raw_r, s->b.p, s->b.len);
        }
        free(clens); free(methods); buf_free(&comp);
        pack_stream(out_rest, raw_r.p, raw_r.len);
        buf_free(&raw_r);
    }
    // cleanup
    for (int i = 0; i < a.nstreams; i++) buf_free(&a.streams[i].b);
    buf_free(&a.struct_stream); buf_free(&a.mm_meta); buf_free(&a.mm_exc); free(mm_dsb.v);
    buf_free(&a.ml1); buf_free(&a.mlx); buf_free(&a.ml2); buf_free(&a.ml_raw);
    buf_free(&a.md_raw); buf_free(&a.md_ref); buf_free(&a.f5_nums); buf_free(&a.f5_raw); buf_free(&a.f5_prefixes);
    buf_free(&a.st_vals); buf_free(&a.st_raw); buf_free(&a.sa_raw);
    free(ml_refs);
    free(a.schema_blob); free(md_refs); free(md_off); free(md_len_arr); free(md_strs); buf_free(&md_calc);
    return 0;
}

// ---------- aux decode ----------
typedef struct { const uint8_t *p; size_t len, pos; } Cur;
static inline uint64_t cur_varint(Cur *c) {
    uint64_t v = 0; int sh = 0;
    while (c->pos < c->len) {
        uint8_t b = c->p[c->pos++];
        v |= (uint64_t)(b & 127) << sh;
        if (!(b & 128)) return v;
        sh += 7; if (sh > 63) break;
    }
    c->pos = c->len; return 0;
}
static inline int cur_varint_chk(Cur *c, uint64_t *out) {
    uint64_t v = 0; int sh = 0;
    while (c->pos < c->len) {
        uint8_t b = c->p[c->pos++];
        v |= (uint64_t)(b & 127) << sh;
        if (!(b & 128)) { *out = v; return 1; }
        sh += 7; if (sh > 63) return 0;
    }
    return 0;
}
static inline const uint8_t *cur_take(Cur *c, size_t n) {
    if (n > c->len - c->pos) { c->pos = c->len; return NULL; }
    const uint8_t *r = c->p + c->pos; c->pos += n; return r;
}

typedef struct { uint16_t tag_id; uint8_t sub; uint8_t method; uint32_t raw_len, comp_len; uint8_t *raw; Cur cur; } DecStream;

static int buf_append_self(Buf *b, size_t off, size_t n) {
    if (off > b->len || n > b->len - off) return -1;
    buf_reserve(b, n);
    if (b->len > b->cap || n > b->cap - b->len) return -1;
    memmove(b->p + b->len, b->p + off, n);
    b->len += n;
    return 0;
}

static int aux_decode_block(const uint8_t *sec_mm, size_t mm_len, const uint8_t *sec_md, size_t md_len,
                            const uint8_t *sec_ml, size_t ml_len, const uint8_t *sec_rest, size_t rest_len,
                            const uint8_t *sec_struct, size_t struct_len,
                            int n_recs, const Rec *recs, const uint32_t *cigs, const RefData *ref,
                            const uint8_t *seq_nib, uint64_t seq_nib_len,
                            const uint8_t *names_blob, const uint32_t *name_off, const uint16_t *name_len, const uint32_t *rec_name_idx,
                            int ver, Buf *aux_out, uint32_t *aux_off_arr, uint32_t *aux_len_arr,
                            MmDeferTok **out_dtoks, int *out_n_dtoks) {
    // decompress sections (raw_len unknown: use zstd frame content size)
    int rc = -1;
    if (out_dtoks) *out_dtoks = NULL;
    if (out_n_dtoks) *out_n_dtoks = 0;
    MmDeferTok *dtoks = NULL; int n_dtoks = 0, cap_dtoks = 0;
    DsBuf mm6_dsb; memset(&mm6_dsb, 0, sizeof(mm6_dsb));
    Buf mm6_str; buf_init(&mm6_str, 256);
    const uint8_t *mm6_meta = NULL; size_t mm6_meta_len = 0, mm6_exc_len = 0;
    Cur mm6_cmeta = { NULL, 0, 0 }, mm6_cexc = { NULL, 0, 0 };
    char mm6_hdrs[256][16]; uint8_t mm6_hlen[256]; int mm6_nhdrs = 0;
    uint32_t mm6_ntokens = 0, mm6_seen = 0;
    int mm6_v6 = (ver >= 6);
    Buf b_struct, b_mm, b_md, b_ml, b_rest;
    buf_init(&b_struct, 4096); buf_init(&b_mm, 4096); buf_init(&b_md, 4096); buf_init(&b_ml, 4096); buf_init(&b_rest, 4096);
    Buf b_mm_hdr, b_mm_delta, b_mm_raw, b_ml1, b_mlx, b_ml2, b_mlraw;
    buf_init(&b_mm_hdr, 1024); buf_init(&b_mm_delta, 4096); buf_init(&b_mm_raw, 1024);
    buf_init(&b_ml1, 4096); buf_init(&b_mlx, 256); buf_init(&b_ml2, 4096); buf_init(&b_mlraw, 256);
    uint8_t *schema_ids = NULL; int schema_off[256], schema_len[256];
    size_t schema_total = 0;
    DecStream ds[AUXS_MAX]; memset(ds, 0, sizeof(ds));
    int nstreams = 0;
    Buf md_store; buf_init(&md_store, 4096);
    uint32_t *md_off = NULL, *md_len_arr = NULL;
    Buf mm_store; buf_init(&mm_store, 4096);
    Buf ml_store; buf_init(&ml_store, 4096);
    uint32_t *mm_off_arr = NULL, *mm_len_arr = NULL, *ml_off_arr = NULL, *ml_len_arr = NULL;
    Buf mlv; buf_init(&mlv, 64);
    uint64_t *prev_mm_deltas = NULL; size_t prev_mm_cap = 0;
    int prev_mm_nd = 0;
    Buf rec_aux; buf_init(&rec_aux, 256);
    Buf md_calc; buf_init(&md_calc, 1024);
    { size_t p = 0; if (unpack_stream(sec_struct, struct_len, &p, &b_struct) != 0 || p != struct_len) goto done; }
    if (!mm6_v6) { b_mm.len = 0; buf_putn(&b_mm, sec_mm, mm_len); }
    { size_t p = 0; if (unpack_stream(sec_md, md_len, &p, &b_md) != 0 || p != md_len) goto done; }
    b_ml.len = 0; buf_putn(&b_ml, sec_ml, ml_len);
    { size_t p = 0; if (unpack_stream(sec_rest, rest_len, &p, &b_rest) != 0 || p != rest_len) goto done; }
    // parse struct
    Cur cs = { b_struct.p, b_struct.len, 0 };
    if (cs.len < 1) goto done;
    int ntags = b_struct.p[cs.pos++];
    if (ntags > 64) goto done;
    TagDef tags[64];
    for (int i = 0; i < ntags; i++) {
        if (cs.pos + 4 > cs.len) goto done;
        tags[i].t0 = b_struct.p[cs.pos]; tags[i].t1 = b_struct.p[cs.pos+1]; tags[i].kind = b_struct.p[cs.pos+2]; tags[i].mode = b_struct.p[cs.pos+3]; cs.pos += 4;
    }
    if (cs.pos + 2 > cs.len) goto done;
    int nschemas = rd_u16(b_struct.p, cs.pos); cs.pos += 2;
    if (nschemas > 256) goto done;
    for (int i = 0; i < nschemas; i++) {
        if (cs.pos + 1 > cs.len) goto done;
        int l = b_struct.p[cs.pos++];
        if (cs.pos + l > cs.len) goto done;
        schema_off[i] = (int)schema_total; schema_len[i] = l;
        schema_ids = (uint8_t*)realloc(schema_ids, schema_total + l);
        if (!schema_ids) goto done;
        memcpy(schema_ids + schema_total, b_struct.p + cs.pos, l); schema_total += l; cs.pos += l;
    }
    Cur cstruct = { b_struct.p + cs.pos, b_struct.len - cs.pos, 0 };
    // parse MM
    Cur cmm = { b_mm.p, b_mm.len, 0 };
    char mm_headers[16][16]; int n_mm_headers = 0;
    Cur cmm_hdr = { NULL, 0, 0 };
    Cur cmm_delta = { NULL, 0, 0 };
    Cur cmm_raw = { NULL, 0, 0 };
    if (mm6_v6) {
        const uint8_t *p = sec_mm; size_t n = mm_len;
        if (n < 4 + 2 + 4 + 4 + 4 || p[0] != 'M' || p[1] != 'M' || p[2] != '6' || p[3] != 1) goto done;
        size_t pos = 4;
        int nh = (int)rd_u16(p, pos); pos += 2;
        if (nh > 255) goto done;
        for (int i = 0; i < nh; i++) {
            if (pos + 1 > n) goto done;
            int l = p[pos++];
            if (l < 1 || l > 15 || pos + (size_t)l > n) goto done;
            memcpy(mm6_hdrs[i], p + pos, (size_t)l); mm6_hdrs[i][l] = 0; mm6_hlen[i] = (uint8_t)l; pos += (size_t)l;
        }
        mm6_nhdrs = nh;
        if (pos + 12 > n) goto done;
        mm6_ntokens = rd_u32(p, pos); pos += 4;
        uint32_t ml = rd_u32(p, pos); pos += 4;
        if (pos + (size_t)ml + 4 > n) goto done;
        mm6_meta = p + pos; mm6_meta_len = ml; pos += ml;
        uint32_t xl = rd_u32(p, pos); pos += 4;
        if (pos + (size_t)xl != n) goto done;
        mm6_exc_len = xl;
        mm6_cmeta = (Cur){ mm6_meta, mm6_meta_len, 0 };
        mm6_cexc = (Cur){ p + pos, mm6_exc_len, 0 };
    } else {
        if (cmm.len < 1) goto done;
        n_mm_headers = b_mm.p[cmm.pos++];
        if (n_mm_headers > 16) goto done;
        for (int i = 0; i < n_mm_headers; i++) {
            if (cmm.pos + 1 > cmm.len) goto done;
            int l = b_mm.p[cmm.pos++]; if (l >= 16 || cmm.pos + l > cmm.len) goto done;
            memcpy(mm_headers[i], b_mm.p + cmm.pos, l); mm_headers[i][l] = 0; cmm.pos += l;
        }
        if (unpack_stream(b_mm.p, b_mm.len, &cmm.pos, &b_mm_hdr) != 0) goto done;
        if (unpack_stream(b_mm.p, b_mm.len, &cmm.pos, &b_mm_delta) != 0) goto done;
        if (unpack_stream(b_mm.p, b_mm.len, &cmm.pos, &b_mm_raw) != 0) goto done;
        if (cmm.pos != cmm.len) goto done;
        cmm_hdr = (Cur){ b_mm_hdr.p, b_mm_hdr.len, 0 };
        cmm_delta = (Cur){ b_mm_delta.p, b_mm_delta.len, 0 };
        cmm_raw = (Cur){ b_mm_raw.p, b_mm_raw.len, 0 };
    }
    // parse ML
    size_t mlpos = 0;
    if (unpack_stream(b_ml.p, b_ml.len, &mlpos, &b_ml1) != 0) goto done;
    if (unpack_stream(b_ml.p, b_ml.len, &mlpos, &b_mlx) != 0) goto done;
    if (unpack_stream(b_ml.p, b_ml.len, &mlpos, &b_ml2) != 0) goto done;
    if (unpack_stream(b_ml.p, b_ml.len, &mlpos, &b_mlraw) != 0) goto done;
    if (mlpos != b_ml.len) goto done;
    Cur cml1 = { b_ml1.p, b_ml1.len, 0 };
    Cur cmlx = { b_mlx.p, b_mlx.len, 0 };
    Cur cml2 = { b_ml2.p, b_ml2.len, 0 };
    Cur cmlraw = { b_mlraw.p, b_mlraw.len, 0 };
    // parse MD
    Cur cmd_raw = { b_md.p, b_md.len, 0 };
    // parse REST
    Cur crest = { b_rest.p, b_rest.len, 0 };
    if (crest.len < 1) goto done;
    int n_f5p = b_rest.p[crest.pos++];
    if (n_f5p > 16) goto done;
    char f5_prefixes[16][256]; int f5_plen[16];
    for (int i = 0; i < n_f5p; i++) {
        if (crest.pos + 1 > crest.len) goto done;
        int l = b_rest.p[crest.pos++]; if (l > 255 || crest.pos + l > crest.len) goto done;
        memcpy(f5_prefixes[i], b_rest.p + crest.pos, l); f5_plen[i] = l; crest.pos += l;
    }
    if (crest.pos + 2 > crest.len) goto done;
    int ns = rd_u16(b_rest.p, crest.pos); crest.pos += 2;
    if (ns > AUXS_MAX) goto done;
    nstreams = ns;
    for (int i = 0; i < nstreams; i++) {
        if (crest.pos + 12 > crest.len) goto done;
        ds[i].tag_id = (uint16_t)rd_u16(b_rest.p, crest.pos); ds[i].sub = b_rest.p[crest.pos+2]; ds[i].method = b_rest.p[crest.pos+3];
        ds[i].raw_len = rd_u32(b_rest.p, crest.pos+4); ds[i].comp_len = rd_u32(b_rest.p, crest.pos+8); crest.pos += 12;
    }
    for (int i = 0; i < nstreams; i++) {
        if (crest.pos + ds[i].comp_len > crest.len) goto done;
        const uint8_t *src = b_rest.p + crest.pos; crest.pos += ds[i].comp_len;
        ds[i].raw = (uint8_t*)malloc(ds[i].raw_len ? ds[i].raw_len : 1);
        if (!ds[i].raw) goto done;
        if (ds[i].method == 1) {
            if (ZSTD_decompress(ds[i].raw, ds[i].raw_len, src, ds[i].comp_len) != ds[i].raw_len) goto done;
        } else {
            if (ds[i].comp_len != ds[i].raw_len) goto done;
            memcpy(ds[i].raw, src, ds[i].raw_len);
        }
        ds[i].cur = (Cur){ ds[i].raw, ds[i].raw_len, 0 };
    }
    // per-record decode
    // md string storage per record: offsets into md_store buffer
    md_off = (uint32_t*)calloc(n_recs + 1, 4); md_len_arr = (uint32_t*)calloc(n_recs + 1, 4);
    if (!md_off || !md_len_arr) goto done;
    mm_off_arr = (uint32_t*)calloc(n_recs + 1, 4); mm_len_arr = (uint32_t*)calloc(n_recs + 1, 4);
    ml_off_arr = (uint32_t*)calloc(n_recs + 1, 4); ml_len_arr = (uint32_t*)calloc(n_recs + 1, 4);
    if (!mm_off_arr || !mm_len_arr || !ml_off_arr || !ml_len_arr) goto done;
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i];
        rec_aux.len = 0;
        uint64_t sid = cur_varint(&cstruct);
        if (sid >= (uint64_t)nschemas) goto done;
        int nt = schema_len[sid]; const uint8_t *ids = schema_ids + schema_off[sid];
        int occ_seen[64]; memset(occ_seen, 0, sizeof(occ_seen));
        int64_t first_val[64]; memset(first_val, 0, sizeof(first_val));
        int mm_ndeltas[4]; int n_mm_toks = 0;
        prev_mm_nd = 0;
        for (int j = 0; j < nt; j++) {
            int id = ids[j]; if (id >= ntags) goto done;
            TagDef *td = &tags[id]; uint8_t kind = td->kind; int oc = occ_seen[id]++;
            buf_put(&rec_aux, td->t0); buf_put(&rec_aux, td->t1);
            if (kind == K_NUM || kind == K_NUM_SIGNED) {
                int64_t val;
                if (td->mode & 1) {
                    if (oc == 1) {
                        DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 1) { s = &ds[k]; break; }
                        if (!s) goto done;
                        val = first_val[id] + unzigzag64(cur_varint(&s->cur));
                    } else {
                        DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                        if (!s) goto done;
                        uint64_t u = cur_varint(&s->cur);
                        val = kind == K_NUM_SIGNED ? unzigzag64(u) : (int64_t)u;
                    }
                } else {
                    DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                    if (!s) goto done;
                    uint64_t u = cur_varint(&s->cur);
                    val = kind == K_NUM_SIGNED ? unzigzag64(u) : (int64_t)u;
                }
                if (oc == 0) first_val[id] = val;
                uint8_t typ;
                if (td->mode & 2) {
                    DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                    if (!s || s->cur.pos >= s->cur.len) goto done;
                    typ = s->cur.p[s->cur.pos++];
                } else if (val < 0) {
                    typ = (val >= -128) ? 'c' : ((val >= -32768) ? 's' : 'i');
                } else {
                    typ = (val <= 255) ? 'C' : ((val <= 65535) ? 'S' : 'I');
                }
                buf_put(&rec_aux, typ);
                if (typ == 'c' || typ == 'C') buf_put(&rec_aux, (uint8_t)val);
                else if (typ == 's' || typ == 'S') buf_put_u16(&rec_aux, (uint16_t)val);
                else buf_put_u32(&rec_aux, (uint32_t)val);
            } else if (kind == K_FLOAT || kind == K_CHAR) {
                DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                if (!s) goto done;
                size_t vl = kind == K_FLOAT ? 4 : 1;
                const uint8_t *v = cur_take(&s->cur, vl); if (!v) goto done;
                buf_put(&rec_aux, kind == K_FLOAT ? 'f' : 'A'); buf_putn(&rec_aux, v, vl);
            } else if (kind == K_STR || kind == K_HEX) {
                uint64_t l = cur_varint(&cstruct);
                DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                if (!s) goto done;
                const uint8_t *v = cur_take(&s->cur, l); if (!v && l) goto done;
                buf_put(&rec_aux, kind == K_STR ? 'Z' : 'H'); buf_putn(&rec_aux, v, l); buf_put(&rec_aux, 0);
            } else if (kind == K_ARR) {
                if (cstruct.pos >= cstruct.len) goto done;
                uint8_t st = cstruct.p[cstruct.pos++];
                uint64_t cnt = cur_varint(&cstruct);
                size_t sz = (st == 'c' || st == 'C') ? 1 : ((st == 's' || st == 'S') ? 2 : 4);
                DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                if (!s) goto done;
                if (cnt > (uint64_t)(s->cur.len - s->cur.pos) / sz) goto done;
                const uint8_t *v = cur_take(&s->cur, (size_t)(cnt * sz)); if (!v && cnt) goto done;
                buf_put(&rec_aux, 'B'); buf_put(&rec_aux, st); buf_put_u32(&rec_aux, (uint32_t)cnt); buf_putn(&rec_aux, v, cnt * sz);
            } else if (kind == K_MM) {
                if (mm6_v6) {
                    if (mm6_cmeta.pos >= mm6_cmeta.len) goto done;
                    uint8_t mk = mm6_meta[mm6_cmeta.pos++];
                    if (mk == 0 || mk == 2) {
                        if (mm6_cmeta.pos >= mm6_cmeta.len) goto done;
                        int np = mm6_meta[mm6_cmeta.pos++];
                        if (np < 1 || np > MM6_MAX_PARTS) goto done;
                        uint8_t hids[MM6_MAX_PARTS];
                        for (int pi = 0; pi < np; pi++) {
                            if (mm6_cmeta.pos >= mm6_cmeta.len) goto done;
                            uint8_t hid = mm6_meta[mm6_cmeta.pos++];
                            if (hid >= mm6_nhdrs) goto done;
                            hids[pi] = hid;
                        }
                        if (mk == 0) {
                            if (r->l_seq > 0) {
                                if (mm_pred_deltas(seq_nib + r->seq_off, r->l_seq, (r->flag & 16) != 0, &mm6_dsb) != 0) goto done;
                            } else mm6_dsb.n = 0;
                            mm6_str.len = 0;
                            for (int pi = 0; pi < np; pi++) {
                                int hl = mm6_hlen[hids[pi]];
                                buf_putn(&mm6_str, mm6_hdrs[hids[pi]], (size_t)hl);
                                if (mm6_dsb.n > 0) {
                                    buf_put(&mm6_str, ',');
                                    for (uint32_t k = 0; k < mm6_dsb.n; k++) { if (k) buf_put(&mm6_str, ','); buf_put_dec(&mm6_str, mm6_dsb.v[k]); }
                                }
                                buf_put(&mm6_str, ';');
                            }
                            buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, mm6_str.p, mm6_str.len); buf_put(&rec_aux, 0);
                            int nd = (mm6_dsb.n >= 2) ? (int)mm6_dsb.n - 1 : 0;
                            for (int pi = 0; pi < np; pi++) { if (n_mm_toks < 4) mm_ndeltas[n_mm_toks] = nd; n_mm_toks++; }
                        } else {
                            uint64_t mlv_len = 0;
                            if (!cur_varint_chk(&mm6_cmeta, &mlv_len) || mlv_len > (1u << 20)) goto done;
                            uint32_t nnums[MM6_MAX_PARTS];
                            for (int pi = 0; pi < np; pi++) {
                                uint64_t nn = 0;
                                if (!cur_varint_chk(&mm6_cmeta, &nn) || nn > (1u << 20)) goto done;
                                nnums[pi] = (uint32_t)nn;
                            }
                            uint64_t pg = 0;
                            if (!cur_varint_chk(&mm6_cmeta, &pg) || pg > 0xFFFFFFFFULL) goto done;
                            buf_put(&rec_aux, 'Z');
                            size_t val_rel = rec_aux.len;
                            buf_reserve(&rec_aux, (size_t)mlv_len);
                            if (rec_aux.len > rec_aux.cap || mlv_len > rec_aux.cap - rec_aux.len) goto done;
                            memset(rec_aux.p + rec_aux.len, 0, (size_t)mlv_len); rec_aux.len += (size_t)mlv_len;
                            buf_put(&rec_aux, 0);
                            if (n_dtoks >= cap_dtoks) {
                                int nc = cap_dtoks ? cap_dtoks * 2 : 64;
                                MmDeferTok *nt = (MmDeferTok*)realloc(dtoks, sizeof(MmDeferTok) * (size_t)nc);
                                if (!nt) goto done;
                                dtoks = nt; cap_dtoks = nc;
                            }
                            MmDeferTok *dt = &dtoks[n_dtoks++];
                            memset(dt, 0, sizeof(*dt));
                            dt->rec_local = (uint32_t)i; dt->aux_rel_off = (uint32_t)val_rel; dt->len = (uint32_t)mlv_len; dt->prim = (uint32_t)pg; dt->nparts = (uint8_t)np;
                            for (int pi = 0; pi < np; pi++) {
                                int hl = mm6_hlen[hids[pi]];
                                dt->hlen[pi] = (uint8_t)hl;
                                memcpy(dt->hdr[pi], mm6_hdrs[hids[pi]], (size_t)hl); dt->hdr[pi][hl] = 0;
                                dt->nnums[pi] = nnums[pi];
                                int nd = (nnums[pi] >= 2) ? (int)nnums[pi] - 1 : 0;
                                if (n_mm_toks < 4) mm_ndeltas[n_mm_toks] = nd; n_mm_toks++;
                            }
                        }
                    } else if (mk == 1) {
                        uint64_t l = 0;
                        if (!cur_varint_chk(&mm6_cexc, &l)) goto done;
                        const uint8_t *v = cur_take(&mm6_cexc, (size_t)l); if (!v && l) goto done;
                        buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, v, (size_t)l); buf_put(&rec_aux, 0);
                        uint32_t p2 = 0;
                        while (p2 < (uint32_t)l && n_mm_toks < 4) {
                            uint32_t e = p2; while (e < (uint32_t)l && v[e] != ';') e++;
                            int commas = 0; for (uint32_t k = p2; k < e; k++) if (v[k] == ',') commas++;
                            mm_ndeltas[n_mm_toks++] = commas >= 2 ? commas - 1 : 0;
                            p2 = e + 1;
                        }
                    } else goto done;
                    mm6_seen++;
                } else {
                if (cstruct.pos >= cstruct.len) goto done;
                uint8_t flag = cstruct.p[cstruct.pos++];
                if (flag == 4) {
                    uint64_t delta = cur_varint(&cstruct);
                    if (delta == 0 || delta > (uint64_t)i) goto done;
                    int ri = i - (int)delta;
                    if (mm_len_arr[ri] == 0) goto done;
                    uint32_t l = mm_len_arr[ri];
                    const uint8_t *v;
                    if (oc == 0) {
                        if (buf_append_self(&mm_store, mm_off_arr[ri], l) != 0) goto done;
                        mm_off_arr[i] = (uint32_t)(mm_store.len - l); mm_len_arr[i] = l;
                        v = mm_store.p + mm_off_arr[i];
                    } else {
                        v = mm_store.p + mm_off_arr[ri];
                    }
                    buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, v, l); buf_put(&rec_aux, 0);
                    {
                        uint32_t p = 0;
                        while (p < l && n_mm_toks < 4) {
                            uint32_t e = p; while (e < l && v[e] != ';') e++;
                            int commas = 0; for (uint32_t k = p; k < e; k++) if (v[k] == ',') commas++;
                            mm_ndeltas[n_mm_toks++] = commas >= 2 ? commas - 1 : 0;
                            p = e + 1;
                        }
                    }
                    prev_mm_nd = 0;
                } else if (flag & 1) {
                    uint64_t l = cur_varint(&cstruct);
                    const uint8_t *v = cur_take(&cmm_raw, l); if (!v && l) goto done;
                    buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, v, l); buf_put(&rec_aux, 0);
                    {
                        uint32_t p = 0;
                        while (p < l && n_mm_toks < 4) {
                            uint32_t e = p; while (e < l && v[e] != ';') e++;
                            int commas = 0; for (uint32_t k = p; k < e; k++) if (v[k] == ',') commas++;
                            mm_ndeltas[n_mm_toks++] = commas >= 2 ? commas - 1 : 0;
                            p = e + 1;
                        }
                    }
                    prev_mm_nd = 0;
                    if (oc == 0) { mm_off_arr[i] = (uint32_t)mm_store.len; mm_len_arr[i] = (uint32_t)l; buf_putn(&mm_store, v, l); }
                } else {
                    uint64_t nparts = cur_varint(&cstruct);
                    uint64_t total_nd = cur_varint(&cstruct);
                    if (nparts > 8) goto done;
                    if (total_nd > (uint64_t)cmm_delta.len) goto done;
                    int same = (flag & 2) != 0;
                    int nd_used = 0;
                    Buf str; buf_init(&str, 256);
                    for (uint64_t pi = 0; pi < nparts; pi++) {
                        if (cmm_hdr.pos >= cmm_hdr.len) { buf_free(&str); goto done; }
                        uint8_t hid = cmm_hdr.p[cmm_hdr.pos++];
                        if (hid >= n_mm_headers) { buf_free(&str); goto done; }
                        if (cmm_hdr.pos >= cmm_hdr.len) { buf_free(&str); goto done; }
                        uint8_t has_mode = cmm_hdr.p[cmm_hdr.pos++];
                        uint64_t mode = cur_varint(&cmm_hdr);
                        uint64_t nd = cur_varint(&cmm_hdr);
                        if (nd > total_nd) { buf_free(&str); goto done; }
                        if (n_mm_toks < 4) mm_ndeltas[n_mm_toks] = (int)nd; n_mm_toks++;
                        buf_putn(&str, mm_headers[hid], strlen(mm_headers[hid]));
                        if (has_mode) { buf_put(&str, ','); char tmp[24]; int tl = snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)mode); if (tl > (int)sizeof(tmp) - 1) tl = (int)sizeof(tmp) - 1; buf_putn(&str, tmp, tl); }
                        for (uint64_t k = 0; k < nd; k++) {
                            uint64_t dv;
                            if (same) { if (nd_used >= prev_mm_nd) { buf_free(&str); goto done; } dv = prev_mm_deltas[nd_used]; }
                            else {
                                if (cmm_delta.pos >= cmm_delta.len) { buf_free(&str); goto done; }
                                dv = cur_varint(&cmm_delta);
                                if ((size_t)nd_used >= prev_mm_cap) {
                                    size_t nc = prev_mm_cap ? prev_mm_cap * 2 : 8192;
                                    while (nc <= (size_t)nd_used) nc *= 2;
                                    uint64_t *np = (uint64_t*)realloc(prev_mm_deltas, sizeof(uint64_t) * nc);
                                    if (!np) { buf_free(&str); goto done; }
                                    prev_mm_deltas = np; prev_mm_cap = nc;
                                }
                                prev_mm_deltas[nd_used] = dv;
                            }
                            nd_used++;
                            buf_put(&str, ','); char tmp[24]; int tl = snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)dv); if (tl > (int)sizeof(tmp) - 1) tl = (int)sizeof(tmp) - 1; buf_putn(&str, tmp, tl);
                        }
                        buf_put(&str, ';');
                    }
                    if ((uint64_t)nd_used != total_nd) { buf_free(&str); goto done; }
                    prev_mm_nd = nd_used;
                    buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, str.p, str.len); buf_put(&rec_aux, 0);
                    if (oc == 0) { mm_off_arr[i] = (uint32_t)mm_store.len; mm_len_arr[i] = (uint32_t)str.len; buf_putn(&mm_store, str.p, str.len); }
                    buf_free(&str);
                }
                }
            } else if (kind == K_ML) {
                if (cstruct.pos >= cstruct.len) goto done;
                uint8_t flag = cstruct.p[cstruct.pos++];
                if (flag == 2) {
                    uint64_t delta = cur_varint(&cstruct);
                    if (delta == 0 || delta > (uint64_t)i) goto done;
                    int ri = i - (int)delta;
                    if (ml_len_arr[ri] == 0) goto done;
                    uint32_t vl = ml_len_arr[ri];
                    const uint8_t *v;
                    if (oc == 0) {
                        if (buf_append_self(&ml_store, ml_off_arr[ri], vl) != 0) goto done;
                        ml_off_arr[i] = (uint32_t)(ml_store.len - vl); ml_len_arr[i] = vl;
                        v = ml_store.p + ml_off_arr[i];
                    } else {
                        v = ml_store.p + ml_off_arr[ri];
                    }
                    buf_put(&rec_aux, 'B'); buf_putn(&rec_aux, v, vl);
                } else if (flag == 0) {
                    if (n_mm_toks != 2) goto done;
                    int n1 = mm_ndeltas[0], n2 = mm_ndeltas[1];
                    const uint8_t *v1 = cur_take(&cml1, n1); const uint8_t *vx = cur_take(&cmlx, 2); const uint8_t *v2 = cur_take(&cml2, n2);
                    if ((!v1 && n1) || !vx || (!v2 && n2)) goto done;
                    mlv.len = 0; buf_put(&mlv, 'C'); buf_put_u32(&mlv, (uint32_t)(n1 + n2 + 2));
                    buf_putn(&mlv, v1, n1); buf_putn(&mlv, vx, 2); buf_putn(&mlv, v2, n2);
                    buf_put(&rec_aux, 'B'); buf_putn(&rec_aux, mlv.p, mlv.len);
                    if (oc == 0) { ml_off_arr[i] = (uint32_t)ml_store.len; ml_len_arr[i] = (uint32_t)mlv.len; buf_putn(&ml_store, mlv.p, mlv.len); }
                } else {
                    if (cstruct.pos >= cstruct.len) goto done;
                    uint8_t st = cstruct.p[cstruct.pos++];
                    uint64_t cnt = cur_varint(&cstruct);
                    size_t sz = (st == 'c' || st == 'C') ? 1 : ((st == 's' || st == 'S') ? 2 : 4);
                    if (cnt > (uint64_t)(cmlraw.len - cmlraw.pos) / sz) goto done;
                    const uint8_t *v = cur_take(&cmlraw, (size_t)(cnt * sz)); if (!v && cnt) goto done;
                    mlv.len = 0; buf_put(&mlv, st); buf_put_u32(&mlv, (uint32_t)cnt); buf_putn(&mlv, v, cnt * sz);
                    buf_put(&rec_aux, 'B'); buf_putn(&rec_aux, mlv.p, mlv.len);
                    if (oc == 0) { ml_off_arr[i] = (uint32_t)ml_store.len; ml_len_arr[i] = (uint32_t)mlv.len; buf_putn(&ml_store, mlv.p, mlv.len); }
                }
            } else if (kind == K_MD) {
                if (cstruct.pos >= cstruct.len) goto done;
                uint8_t flag = cstruct.p[cstruct.pos++];
                const uint8_t *mdp = NULL; uint32_t mdl = 0;
                size_t md_src_off = 0; int md_dup = 0;
                if (flag == 0) {
                    int ok = 0;
                    if (r->l_seq > 0 && r->pos >= 0 && ref && r->ref_id >= 0 && (uint32_t)r->ref_id < ref->n_map) {
                        uint16_t c = ref->ref_map[r->ref_id];
                        if (c != 0xFFFF && c < ref->n_ref) {
                            const uint8_t *rs = ref->seq + ref->seq_off[c]; uint64_t rlen = ref->seq_len_arr[c];
                            if (build_md(cigs + r->cig_off, r->n_cig, seq_nib, r->seq_off, r->l_seq, rs, rlen, r->pos, &md_calc)) { mdp = md_calc.p; mdl = (uint32_t)md_calc.len; ok = 1; }
                        }
                    }
                    if (!ok) goto done;
                } else if (flag == 1) {
                    uint64_t delta = cur_varint(&cstruct);
                    if (delta == 0 || delta > (uint64_t)i) goto done;
                    int ri = i - (int)delta;
                    if (md_len_arr[ri] == 0) goto done;
                    md_src_off = md_off[ri]; mdl = md_len_arr[ri]; md_dup = 1;
                } else if (flag == 2) {
                    uint64_t l = cur_varint(&cstruct);
                    mdp = cur_take(&cmd_raw, l); if (!mdp && l) goto done; mdl = (uint32_t)l;
                } else goto done;
                // store md string for future refs
                md_off[i] = (uint32_t)md_store.len; md_len_arr[i] = mdl;
                if (md_dup) {
                    if (buf_append_self(&md_store, md_src_off, mdl) != 0) goto done;
                    mdp = md_store.p + md_off[i];
                } else {
                    buf_putn(&md_store, mdp, mdl);
                }
                buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, mdp, mdl); buf_put(&rec_aux, 0);
            } else if (kind == K_F5) {
                if (cstruct.pos >= cstruct.len) goto done;
                uint8_t flag = cstruct.p[cstruct.pos++];
                if (flag == 0) {
                    if (cstruct.pos >= cstruct.len) goto done;
                    uint8_t pid = cstruct.p[cstruct.pos++]; if (pid >= n_f5p) goto done;
                    DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                    if (!s) goto done;
                    uint64_t num = cur_varint(&s->cur);
                    buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, f5_prefixes[pid], f5_plen[pid]);
                    char tmp[32]; int tl = snprintf(tmp, sizeof(tmp), "%llu.pod5", (unsigned long long)num); if (tl > (int)sizeof(tmp) - 1) tl = (int)sizeof(tmp) - 1; buf_putn(&rec_aux, tmp, tl); buf_put(&rec_aux, 0);
                } else {
                    uint64_t l = cur_varint(&cstruct);
                    DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 1) { s = &ds[k]; break; }
                    if (!s) goto done;
                    const uint8_t *v = cur_take(&s->cur, l); if (!v && l) goto done;
                    buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, v, l); buf_put(&rec_aux, 0);
                }
            } else if (kind == K_ST) {
                if (cstruct.pos >= cstruct.len) goto done;
                uint8_t flag = cstruct.p[cstruct.pos++];
                if (flag == 0) {
                    DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                    if (!s) goto done;
                    int64_t day = unzigzag64(cur_varint(&s->cur));
                    uint64_t packed = cur_varint(&s->cur);
                    int flen = (int)(packed & 3) + 1; uint64_t tod_ms = packed >> 2;
                    // civil from days
                    int64_t z = day + 719468; int64_t era = (z >= 0 ? z : z - 146096) / 146097; int64_t doe = z - era * 146097;
                    int64_t yoe = (doe - doe/1460 + doe/36524 - doe/146096) / 365; int64_t y = yoe + era * 400;
                    int64_t doy = doe - (365*yoe + yoe/4 - yoe/100); int64_t mp = (5*doy + 2) / 153;
                    int64_t d = doy - (153*mp+2)/5 + 1; int64_t mo = mp + (mp < 10 ? 3 : -9); y += (mo <= 2);
                    int hh = (int)(tod_ms / 3600000); tod_ms %= 3600000; int mi = (int)(tod_ms / 60000); tod_ms %= 60000; int ss = (int)(tod_ms / 1000); int ms = (int)(tod_ms % 1000);
                    int fv = flen == 1 ? ms / 100 : (flen == 2 ? ms / 10 : ms);
                    char tmp[96]; int tl = snprintf(tmp, sizeof(tmp), "%04d-%02d-%02dT%02d:%02d:%02d.%0*d+00:00", (int)y, (int)mo, (int)d, hh, mi, ss, flen, fv);
                    if (tl > (int)sizeof(tmp) - 1) tl = (int)sizeof(tmp) - 1;
                    buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, tmp, tl); buf_put(&rec_aux, 0);
                } else {
                    uint64_t l = cur_varint(&cstruct);
                    DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 1) { s = &ds[k]; break; }
                    if (!s) goto done;
                    const uint8_t *v = cur_take(&s->cur, l); if (!v && l) goto done;
                    buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, v, l); buf_put(&rec_aux, 0);
                }
            } else if (kind == K_SA) {
                uint64_t l = cur_varint(&cstruct);
                DecStream *s = NULL; for (int k = 0; k < nstreams; k++) if (ds[k].tag_id == id && ds[k].sub == 0) { s = &ds[k]; break; }
                if (!s) goto done;
                const uint8_t *v = cur_take(&s->cur, l); if (!v && l) goto done;
                buf_put(&rec_aux, 'Z'); buf_putn(&rec_aux, v, l); buf_put(&rec_aux, 0);
            }
        }
        aux_off_arr[i] = (uint32_t)aux_out->len; aux_len_arr[i] = (uint32_t)rec_aux.len;
        buf_putn(aux_out, rec_aux.p, rec_aux.len);
    }
    if (mm6_v6) {
        if (mm6_seen != mm6_ntokens) goto done;
        if (mm6_cmeta.pos != mm6_meta_len || mm6_cexc.pos != mm6_exc_len) goto done;
    }
    if (out_dtoks) { *out_dtoks = dtoks; dtoks = NULL; }
    if (out_n_dtoks) *out_n_dtoks = n_dtoks;
    rc = 0;
done:
    free(dtoks); free(mm6_dsb.v); buf_free(&mm6_str);
    for (int i = 0; i < nstreams; i++) free(ds[i].raw);
    free(schema_ids); free(md_off); free(md_len_arr); free(prev_mm_deltas);
    free(mm_off_arr); free(mm_len_arr); free(ml_off_arr); free(ml_len_arr);
    buf_free(&rec_aux); buf_free(&md_calc); buf_free(&md_store);
    buf_free(&mm_store); buf_free(&ml_store); buf_free(&mlv);
    buf_free(&b_struct); buf_free(&b_mm); buf_free(&b_md); buf_free(&b_ml); buf_free(&b_rest);
    buf_free(&b_mm_hdr); buf_free(&b_mm_delta); buf_free(&b_mm_raw);
    buf_free(&b_ml1); buf_free(&b_mlx); buf_free(&b_ml2); buf_free(&b_mlraw);
    return rc;
}

// ---------- helpers for sections ----------
typedef struct { uint8_t id, method; uint32_t raw_len, comp_len; Buf data; } Section;
static void sec_zstd(Section *s, uint8_t id, const uint8_t *raw, size_t n) {
    s->id = id; s->raw_len = (uint32_t)n; buf_init(&s->data, 64);
    if (n == 0) { s->method = METHOD_RAW; s->comp_len = 0; return; }
    if (zstd_comp(raw, n, &s->data, ZSTD_LEVEL) == 0 && s->data.len < n) { s->method = METHOD_ZSTD; s->comp_len = (uint32_t)s->data.len; }
    else { s->method = METHOD_RAW; s->data.len = 0; buf_putn(&s->data, raw, n); s->comp_len = (uint32_t)n; }
}
static void sec_take(Section *s, uint8_t id, uint8_t method, uint32_t raw_len, Buf *data) {
    s->id = id; s->method = method; s->raw_len = raw_len; s->comp_len = (uint32_t)data->len; s->data = *data; data->p = NULL; data->len = data->cap = 0;
}

static uint32_t *b2_recip_table(uint32_t limit) {
    uint32_t *t = (uint32_t*)malloc(4 * (limit + 4));
    for (uint32_t i = 0; i < limit + 4; i++) t[i] = (uint32_t)((1u << 24) / (2 * i + 2));
    return t;
}
static inline uint32_t b2_op_class(uint32_t op) {
    if (op == 0 || op == 7 || op == 8) return 0; if (op == 1) return 1; if (op == 2) return 2; if (op == 3) return 3; if (op == 4) return 4; return 5;
}
static inline uint64_t b2_ref_span(const uint32_t *cig, int n) {
    uint64_t s = 0;
    for (int i = 0; i < n; i++) { uint32_t op = cig[i] & 15, len = cig[i] >> 4; if (op == 0 || op == 2 || op == 3 || op == 7 || op == 8) s += len; }
    return s;
}
static inline uint16_t b2_reg2bin(int64_t beg, int64_t end) {
    int64_t e = end - 1; if (e < beg) e = beg;
    if ((beg >> 14) == (e >> 14)) return (uint16_t)(((1 << 15) - 1) / 7 + (beg >> 14));
    if ((beg >> 17) == (e >> 17)) return (uint16_t)(((1 << 12) - 1) / 7 + (beg >> 17));
    if ((beg >> 20) == (e >> 20)) return (uint16_t)(((1 << 9) - 1) / 7 + (beg >> 20));
    if ((beg >> 23) == (e >> 23)) return (uint16_t)(((1 << 6) - 1) / 7 + (beg >> 23));
    if ((beg >> 26) == (e >> 26)) return (uint16_t)(((1 << 3) - 1) / 7 + (beg >> 26));
    return 0;
}

// ---------- QUAL encode/decode ----------
static int qual_encode(const Model *m, const uint8_t *raw, const Rec *recs, int n_recs, const uint32_t *cigs,
                       const RefData *ref, const uint8_t *seq_nib, uint64_t seq_nib_len, const uint8_t *skip_qual,
                       Buf *out_freq, Buf *out_bin, Buf *out_esc, Buf *out_stats, int *has_esc_out) {
    QWork w; qwork_init(&w, m);
    FEnc fe; fenc_init(&fe, out_freq);
    Buf bin; buf_init(&bin, 1024);
    BEnc be; benc_init(&be, &bin);
    uint32_t *hq_counts = (uint32_t*)calloc(1, 4);
    uint32_t *esc_counts = (uint32_t*)calloc(1, 4);
    uint32_t *recip = b2_recip_table(COUNT_LIMIT);
    int has_esc = 0;
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i]; uint32_t L = r->l_seq; if (L == 0) continue;
        if (skip_qual[i]) continue;
        const uint8_t *qb = raw + r->qual_off;
        int all_ff = 1; for (uint32_t t = 0; t < L; t++) if (qb[t] != 0xFF) { all_ff = 0; break; }
        uint8_t hb = all_ff ? 0 : 1;
        uint32_t hp = model_prob(hq_counts, 0, recip); benc_bit(&be, hp, hb); model_update(hq_counts, 0, hb, COUNT_LIMIT);
        if (!hb) continue;
        for (uint32_t t = 0; t < L; t++) if (qb[t] > 90) { has_esc = 1; break; }
    }
    // second pass: actual encode (we need has_esc known before encoding escape bits; for corpora has_esc=0)
    // reset binary coder and redo has_q bits
    bin.len = 0; benc_init(&be, &bin); memset(hq_counts, 0, 4);
    uint8_t *s = NULL; uint8_t *refb = NULL, *aligned = NULL, *indel = NULL, *clip = NULL, *refhpv = NULL, *match = NULL;
    uint32_t capL = 0;
    uint16_t fv[BAMQ_NFEAT_MAX];
    uint16_t *fvb = NULL; float *slogits = NULL; SmeWork sw; int sme_ready = 0;
    if (m->sme_ok) {
        fvb = (uint16_t*)calloc((size_t)16 * BAMQ_NFEAT_MAX, sizeof(uint16_t));
        slogits = (float*)aligned_alloc(64, ((size_t)16 * 96 * sizeof(float) + 64 + 63) & ~(size_t)63);
        if (fvb && slogits && sme_work_init(&sw, m, 16)) sme_ready = 1;
        else { free(fvb); free(slogits); fvb = NULL; slogits = NULL; }
    }
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i]; uint32_t L = r->l_seq; if (L == 0) continue;
        if (skip_qual[i]) continue;
        const uint8_t *qb = raw + r->qual_off;
        int all_ff = 1; for (uint32_t t = 0; t < L; t++) if (qb[t] != 0xFF) { all_ff = 0; break; }
        uint8_t hb = all_ff ? 0 : 1;
        uint32_t hp = model_prob(hq_counts, 0, recip); benc_bit(&be, hp, hb); model_update(hq_counts, 0, hb, COUNT_LIMIT);
        if (!hb) continue;
        if (L > capL) {
            capL = L + 1024;
            s = (uint8_t*)realloc(s, capL); refb = (uint8_t*)realloc(refb, capL); aligned = (uint8_t*)realloc(aligned, capL);
            indel = (uint8_t*)realloc(indel, capL); clip = (uint8_t*)realloc(clip, capL); refhpv = (uint8_t*)realloc(refhpv, capL); match = (uint8_t*)realloc(match, capL);
        }
        for (uint32_t t = 0; t < L; t++) { uint8_t nb = (t & 1) ? (raw[r->seq_off + (t>>1)] & 15) : (raw[r->seq_off + (t>>1)] >> 4); s[t] = b2_nib_code(nb); }
        b2_align_read((int)L, s, cigs + r->cig_off, r->n_cig, r->ref_id, r->pos, ref, refb, aligned, indel, clip, refhpv, match);
        double rsum = 0, rsq = 0; for (uint32_t t = 0; t < L; t++) { rsum += qb[t]; rsq += (double)qb[t]*qb[t]; }
        double rmean_d = rsum / L; double rvar = rsq / L - rmean_d*rmean_d; if (rvar < 0) rvar = 0;
        int rmean_b = (int)(rmean_d + 0.5); if (rmean_b > 90) rmean_b = 90;
        int rstd_b = (int)(sqrt(rvar) * 0.5); if (rstd_b > 15) rstd_b = 15;
        buf_put(out_stats, (uint8_t)rmean_b); buf_put(out_stats, (uint8_t)rstd_b);
        int fb0 = (r->flag == 0 || r->flag == 16) ? 0 : ((r->flag == 256 || r->flag == 272) ? 1 : ((r->flag == 2048 || r->flag == 2064) ? 2 : 3));
        int flagb = fb0 * 2 + ((r->flag & 16) ? 1 : 0);
        int mapqb = r->mapq >> 4; if (mapqb > 3) mapqb = 3;
        QState st; qstate_init(&st, (int)L, s, m, flagb, mapqb, rmean_b, rstd_b);
        st.refb = refb; st.aligned = aligned; st.indel = indel; st.clip = clip; st.refhpv = refhpv; st.match = match;
        if (sme_ready) {
            for (uint32_t t = 0; t < L; ) {
                int n = (int)((L - t) < 16 ? (L - t) : 16);
                for (int k = 0; k < n; k++) {
                    qstate_compute(&st, fvb + (size_t)k * BAMQ_NFEAT_MAX);
                    qstate_update(&st, qb[t + k]);
                }
                sme_model_forward_batch(m, fvb, n, slogits, 96, &sw);
                for (int k = 0; k < n; k++) {
                    logits_to_freq(m, slogits + (size_t)k * 96, w.freq, w.cum);
                    uint8_t q = qb[t + k];
                    if (has_esc) {
                        uint8_t esc = q > 90 ? 1 : 0;
                        uint32_t ep = model_prob(esc_counts, 0, recip); benc_bit(&be, ep, esc); model_update(esc_counts, 0, esc, COUNT_LIMIT);
                        if (esc) { buf_put(out_esc, q); continue; }
                    }
                    fenc_freq(&fe, w.cum[q], w.freq[q], 65536);
                }
                t += (uint32_t)n;
            }
        } else {
            for (uint32_t t = 0; t < L; t++) {
                qstate_compute(&st, fv);
                model_forward(m, fv, w.logits, &w);
                logits_to_freq(m, w.logits, w.freq, w.cum);
                uint8_t q = qb[t];
                if (has_esc) {
                    uint8_t esc = q > 90 ? 1 : 0;
                    uint32_t ep = model_prob(esc_counts, 0, recip); benc_bit(&be, ep, esc); model_update(esc_counts, 0, esc, COUNT_LIMIT);
                    if (esc) { buf_put(out_esc, q); qstate_update(&st, q); continue; }
                }
                fenc_freq(&fe, w.cum[q], w.freq[q], 65536);
                qstate_update(&st, q);
            }
        }
    }
    fenc_finish(&fe);
    benc_finish(&be);
    *out_bin = bin;
    *has_esc_out = has_esc;
    free(s); free(refb); free(aligned); free(indel); free(clip); free(refhpv); free(match);
    free(hq_counts); free(esc_counts); free(recip);
    if (sme_ready) sme_work_free(&sw);
    free(fvb); free(slogits);
    qwork_free(&w);
    return 0;
}

typedef struct {
    const Model *m;
    const uint8_t *freq_src; size_t freq_len;
    const uint8_t *bin_src; size_t bin_len;
    const uint8_t *esc_src; size_t esc_len;
    const uint8_t *stats_src; size_t stats_len;
    int has_esc;
    const Rec *recs; int n_recs;
    const uint32_t *cigs;
    const RefData *ref;
    const uint8_t *seq_nib; uint64_t seq_nib_len;
    const uint8_t *skip_qual;
    uint8_t *qual_out; uint64_t qual_total;
    FDec fd; BDec bd;
    uint32_t *hq_counts, *esc_counts, *recip;
    uint8_t *s, *refb, *aligned, *indel, *clip, *refhpv, *match;
    uint32_t capL;
    uint64_t qpos, spos, epos;
    int rec_i;
    uint32_t t, L;
    int active;
    QState st;
} QualJob;

static int qual_job_init(QualJob *j, const Model *m, const uint8_t *freq_src, size_t freq_len, const uint8_t *bin_src, size_t bin_len,
                         const uint8_t *esc_src, size_t esc_len, const uint8_t *stats_src, size_t stats_len, int has_esc,
                         const Rec *recs, int n_recs, const uint32_t *cigs, const RefData *ref,
                         const uint8_t *seq_nib, uint64_t seq_nib_len, const uint8_t *skip_qual, uint8_t *qual_out, uint64_t qual_total) {
    memset(j, 0, sizeof(*j));
    j->m = m; j->freq_src = freq_src; j->freq_len = freq_len; j->bin_src = bin_src; j->bin_len = bin_len;
    j->esc_src = esc_src; j->esc_len = esc_len; j->stats_src = stats_src; j->stats_len = stats_len; j->has_esc = has_esc;
    j->recs = recs; j->n_recs = n_recs; j->cigs = cigs; j->ref = ref;
    j->seq_nib = seq_nib; j->seq_nib_len = seq_nib_len; j->skip_qual = skip_qual;
    j->qual_out = qual_out; j->qual_total = qual_total;
    fdec_init(&j->fd, freq_src, freq_len);
    bdec_init(&j->bd, bin_src, bin_len);
    j->hq_counts = (uint32_t*)calloc(1, 4);
    j->esc_counts = (uint32_t*)calloc(1, 4);
    j->recip = b2_recip_table(COUNT_LIMIT);
    j->active = 1;
    if (!j->hq_counts || !j->esc_counts || !j->recip) return -1;
    return 0;
}
static void qual_job_free(QualJob *j) {
    free(j->hq_counts); free(j->esc_counts); free(j->recip);
    free(j->s); free(j->refb); free(j->aligned); free(j->indel); free(j->clip); free(j->refhpv); free(j->match);
    memset(j, 0, sizeof(*j));
}
static int qual_job_prepare(QualJob *j, uint16_t *fv) {
    for (;;) {
        if (j->t >= j->L) {
            if (j->L > 0) { j->rec_i++; j->L = 0; j->t = 0; }
            if (j->rec_i >= j->n_recs) { j->active = 0; return 0; }
            const Rec *r = &j->recs[j->rec_i];
            j->qpos = r->qual_off;
            uint32_t L = r->l_seq;
            if (L == 0) { j->rec_i++; j->t = 0; j->L = 0; continue; }
            if (j->skip_qual[j->rec_i]) { j->rec_i++; j->t = 0; j->L = 0; continue; }
            uint32_t hp = model_prob(j->hq_counts, 0, j->recip);
            uint8_t hb = bdec_bit(&j->bd, hp);
            model_update(j->hq_counts, 0, hb, COUNT_LIMIT);
            if (!hb) {
                if (j->qpos + L > j->qual_total) return -1;
                for (uint32_t t = 0; t < L; t++) j->qual_out[j->qpos++] = 0xFF;
                j->rec_i++; j->t = 0; j->L = 0; continue;
            }
            if (j->spos + 2 > j->stats_len) return -1;
            int rmean_b = j->stats_src[j->spos++], rstd_b = j->stats_src[j->spos++];
            if (L > j->capL) {
                j->capL = L + 1024;
                j->s = (uint8_t*)realloc(j->s, j->capL);
                j->refb = (uint8_t*)realloc(j->refb, j->capL);
                j->aligned = (uint8_t*)realloc(j->aligned, j->capL);
                j->indel = (uint8_t*)realloc(j->indel, j->capL);
                j->clip = (uint8_t*)realloc(j->clip, j->capL);
                j->refhpv = (uint8_t*)realloc(j->refhpv, j->capL);
                j->match = (uint8_t*)realloc(j->match, j->capL);
                if (!j->s || !j->refb || !j->aligned || !j->indel || !j->clip || !j->refhpv || !j->match) return -1;
            }
            for (uint32_t t = 0; t < L; t++) {
                uint8_t nb = (t & 1) ? (j->seq_nib[r->seq_off + (t >> 1)] & 15) : (j->seq_nib[r->seq_off + (t >> 1)] >> 4);
                j->s[t] = b2_nib_code(nb);
            }
            b2_align_read((int)L, j->s, j->cigs + r->cig_off, r->n_cig, r->ref_id, r->pos, j->ref, j->refb, j->aligned, j->indel, j->clip, j->refhpv, j->match);
            int fb0 = (r->flag == 0 || r->flag == 16) ? 0 : ((r->flag == 256 || r->flag == 272) ? 1 : ((r->flag == 2048 || r->flag == 2064) ? 2 : 3));
            int flagb = fb0 * 2 + ((r->flag & 16) ? 1 : 0);
            int mapqb = r->mapq >> 4; if (mapqb > 3) mapqb = 3;
            qstate_init(&j->st, (int)L, j->s, j->m, flagb, mapqb, rmean_b, rstd_b);
            j->st.refb = j->refb; j->st.aligned = j->aligned; j->st.indel = j->indel; j->st.clip = j->clip; j->st.refhpv = j->refhpv; j->st.match = j->match;
            j->L = L; j->t = 0;
        }
        qstate_compute(&j->st, fv);
        return 1;
    }
}
static int qual_job_finish(QualJob *j, const uint32_t *freq, const uint32_t *cum) {
    uint8_t q;
    if (j->has_esc) {
        uint32_t ep = model_prob(j->esc_counts, 0, j->recip);
        uint8_t esc = bdec_bit(&j->bd, ep);
        model_update(j->esc_counts, 0, esc, COUNT_LIMIT);
        if (esc) {
            if (j->epos >= j->esc_len) return -1;
            q = j->esc_src[j->epos++];
            if (j->qpos >= j->qual_total) return -1;
            j->qual_out[j->qpos++] = q;
            qstate_update(&j->st, q);
            j->t++;
            return 0;
        }
    }
    uint32_t sym = fdec_freq(&j->fd, 65536, cum, freq, j->m->nout);
    if (sym >= 91) return -1;
    q = (uint8_t)sym;
    if (j->qpos >= j->qual_total) return -1;
    j->qual_out[j->qpos++] = q;
    qstate_update(&j->st, q);
    j->t++;
    return 0;
}
static int qual_decode_one(QualJob *j, const Model *m) {
    QWork w; qwork_init(&w, m);
    uint16_t fv[BAMQ_NFEAT_MAX];
    int rc = 0;
    for (;;) {
        int r = qual_job_prepare(j, fv);
        if (r < 0) { rc = -1; break; }
        if (r == 0) break;
        model_forward(m, fv, w.logits, &w);
        logits_to_freq(m, w.logits, w.freq, w.cum);
        if (qual_job_finish(j, w.freq, w.cum) < 0) { rc = -1; break; }
    }
    if (rc == 0 && (j->fd.over || j->bd.over || j->epos != j->esc_len)) rc = -1;
    qwork_free(&w);
    return rc;
}
#ifdef __ARM_NEON
typedef struct {
    const Model *m;
    int nt;
    int8_t *xbuf, *h1buf, *h2buf;
    uint16_t fv[BAMQ_NFEAT_MAX];
    float logits[BAMQ_NOUT];
    int r0_0[16], r1_0[16], r0_1[16], r1_1[16], ro0[16], ro1[16];
    float inv_h1, inv_h2;
    atomic_int arrive, gen, stop;
} QTeam;

typedef struct { QTeam *t; int tid; } QTeamArg;

static void qteam_barrier(QTeam *t) {
    int gen = atomic_load_explicit(&t->gen, memory_order_acquire);
    if (atomic_fetch_add_explicit(&t->arrive, 1, memory_order_acq_rel) == t->nt - 1) {
        atomic_store_explicit(&t->arrive, 0, memory_order_relaxed);
        atomic_fetch_add_explicit(&t->gen, 1, memory_order_release);
    } else {
        while (atomic_load_explicit(&t->gen, memory_order_acquire) == gen) {
            __asm__ volatile("yield" ::: "memory");
        }
    }
}

static void qteam_embed(QTeam *t, const uint16_t *fv) {
    const Model *m = t->m;
    int8_t *x = t->xbuf;
    for (int f = 0; f < m->nfeat; f++) {
        const int8_t *src = m->E_buf + m->E_off[f] + (size_t)fv[f] * m->dim[f];
        uint64_t v; memcpy(&v, src, 8); memcpy(x, &v, 8);
        x += m->dim[f];
    }
    int off = (int)(x - t->xbuf);
    for (int i = off; i < m->Dpad; i++) t->xbuf[i] = 0;
}

static int qteam_forward(QTeam *t, int tid) {
    qteam_barrier(t);
    if (atomic_load_explicit(&t->stop, memory_order_acquire)) return 0;
    const Model *m = t->m;
    if (t->r1_0[tid] > t->r0_0[tid]) {
        gemm_relu_8(m->W0 + (size_t)t->r0_0[tid] * m->Dpad, t->r1_0[tid] - t->r0_0[tid], m->Dpad, t->xbuf,
                    m->s_W0 + t->r0_0[tid], m->b0 + t->r0_0[tid], t->inv_h1, t->h1buf + t->r0_0[tid]);
    }
    qteam_barrier(t);
    if (m->H2 > 0 && t->r1_1[tid] > t->r0_1[tid]) {
        gemm_relu_8(m->W1 + (size_t)t->r0_1[tid] * m->H1pad, t->r1_1[tid] - t->r0_1[tid], m->H1pad, t->h1buf,
                    m->s_W1 + t->r0_1[tid], m->b1 + t->r0_1[tid], t->inv_h2, t->h2buf + t->r0_1[tid]);
    }
    qteam_barrier(t);
    const int8_t *hlast = m->H2 > 0 ? t->h2buf : t->h1buf;
    int hlastpad = m->H2 > 0 ? m->H2pad : m->H1pad;
    if (t->ro1[tid] > t->ro0[tid]) {
        gemm_out_8(m->Wout + (size_t)t->ro0[tid] * hlastpad, t->ro1[tid] - t->ro0[tid], hlastpad, hlast,
                   m->s_Wout + t->ro0[tid], m->bout + t->ro0[tid], t->logits + t->ro0[tid]);
    }
    qteam_barrier(t);
    return 1;
}

static void *qteam_worker(void *arg) {
    QTeamArg *a = (QTeamArg*)arg;
    while (qteam_forward(a->t, a->tid)) { }
    return NULL;
}

static int qteam_init(QTeam *t, const Model *m, int nt) {
    memset(t, 0, sizeof(*t));
    t->m = m; t->nt = nt;
    t->xbuf = (int8_t*)calloc(1, (size_t)m->Dpad + 16);
    t->h1buf = (int8_t*)calloc(1, (size_t)m->H1pad + 16);
    t->h2buf = (int8_t*)calloc(1, (size_t)(m->H2pad > 0 ? m->H2pad : 16) + 16);
    if (!t->xbuf || !t->h1buf || !t->h2buf) { free(t->xbuf); free(t->h1buf); free(t->h2buf); t->xbuf = NULL; t->h1buf = NULL; t->h2buf = NULL; return -1; }
    t->inv_h1 = 1.0f / m->s_h1;
    t->inv_h2 = m->H2 > 0 ? 1.0f / m->s_h2 : 1.0f;
    for (int tid = 0; tid < nt; tid++) {
        int r0 = (m->H1 * tid / nt) & ~7, r1 = (m->H1 * (tid + 1) / nt) & ~7;
        if (tid == nt - 1) r1 = m->H1;
        t->r0_0[tid] = r0; t->r1_0[tid] = r1;
        int s0 = (m->H2 * tid / nt) & ~7, s1 = (m->H2 * (tid + 1) / nt) & ~7;
        if (tid == nt - 1) s1 = m->H2;
        t->r0_1[tid] = s0; t->r1_1[tid] = s1;
        int o0 = (m->nout * tid / nt), o1 = (m->nout * (tid + 1) / nt);
        if (tid == nt - 1) o1 = m->nout;
        t->ro0[tid] = o0; t->ro1[tid] = o1;
    }
    atomic_init(&t->arrive, 0); atomic_init(&t->gen, 0); atomic_init(&t->stop, 0);
    return 0;
}
#endif

static int qual_decode_one_team(QualJob *j, const Model *m, int nt) {
#ifdef __ARM_NEON
    if (nt <= 1) return qual_decode_one(j, m);
    if (nt > 8) nt = 8;
    QTeam t;
    if (qteam_init(&t, m, nt) != 0) return qual_decode_one(j, m);
    QTeamArg args[16];
    pthread_t th[16];
    int created = 1;
    for (int tid = 1; tid < nt; tid++) {
        args[tid].t = &t; args[tid].tid = tid;
        if (pthread_create(&th[tid], NULL, qteam_worker, &args[tid]) != 0) break;
        created++;
    }
    if (created < nt) {
        atomic_store_explicit(&t.stop, 1, memory_order_release);
        t.nt = created;
        qteam_barrier(&t);
        for (int tid = 1; tid < created; tid++) pthread_join(th[tid], NULL);
        free(t.xbuf); free(t.h1buf); free(t.h2buf);
        return qual_decode_one(j, m);
    }
    uint32_t freq[BAMQ_NOUT], cum[BAMQ_NOUT];
    int rc = 0;
    for (;;) {
        int r = qual_job_prepare(j, t.fv);
        if (r < 0) { rc = -1; break; }
        if (r == 0) break;
        qteam_embed(&t, t.fv);
        qteam_forward(&t, 0);
        logits_to_freq(m, t.logits, freq, cum);
        if (qual_job_finish(j, freq, cum) < 0) { rc = -1; break; }
    }
    atomic_store_explicit(&t.stop, 1, memory_order_release);
    qteam_barrier(&t);
    for (int tid = 1; tid < nt; tid++) pthread_join(th[tid], NULL);
    if (rc == 0 && (j->fd.over || j->bd.over || j->epos != j->esc_len)) rc = -1;
    free(t.xbuf); free(t.h1buf); free(t.h2buf);
    return rc;
#else
    (void)nt;
    return qual_decode_one(j, m);
#endif
}

static int qual_decode_batch(const Model *m, QualJob **jobs, int C, SmeWork *sw) {
    uint16_t *fv = (uint16_t*)calloc((size_t)C * BAMQ_NFEAT_MAX, sizeof(uint16_t));
    float *logits = (float*)aligned_alloc(64, ((size_t)C * 96 * sizeof(float) + 64 + 63) & ~(size_t)63);
    if (!fv || !logits) { free(fv); free(logits); return -1; }
    uint32_t freq[BAMQ_NOUT], cum[BAMQ_NOUT];
    int rc = 0;
    for (;;) {
        int active = 0;
        for (int c = 0; c < C; c++) {
            if (jobs[c]->active) {
                int r = qual_job_prepare(jobs[c], fv + (size_t)c * BAMQ_NFEAT_MAX);
                if (r < 0) { rc = -1; goto done; }
                if (r == 0) jobs[c]->active = 0;
                else active++;
            }
        }
        if (!active) break;
        sme_model_forward_batch(m, fv, C, logits, 96, sw);
        for (int c = 0; c < C; c++) {
            if (jobs[c]->active) {
                logits_to_freq(m, logits + (size_t)c * 96, freq, cum);
                if (qual_job_finish(jobs[c], freq, cum) < 0) { rc = -1; goto done; }
            }
        }
    }
    for (int c = 0; c < C; c++) {
        if (jobs[c]->fd.over || jobs[c]->bd.over || jobs[c]->epos != jobs[c]->esc_len) { rc = -1; break; }
    }
done:
    free(fv); free(logits);
    return rc;
}

uint32_t g_sec_comp[N_SECTIONS]; uint32_t g_sec_raw[N_SECTIONS]; uint32_t g_sec_total[N_SECTIONS];
// ---------- clip method 2: reference-aligned soft clips ----------
#define CLIP_K 13
#define CLIP_NKEY (1u << (2 * CLIP_K))
#define CLIP_BAND 24
#define CLIP_MINLEN 64

typedef struct { uint32_t *kstart; uint32_t *kpos; uint32_t n_ref; } ClipIndex;

typedef struct { uint32_t off, len; } ClipRun;

typedef struct {
    int ok; int s, e; int rstart, rend;
    int matches, mm, ins, del; int strand, contig;
    uint8_t *path; int path_n;
} ClipSegRes;

typedef struct {
    int8_t *tb; int tb_cap;
    int prev[2 * CLIP_BAND + 1], cur[2 * CLIP_BAND + 1];
    uint8_t *ops; int *rp; int *sp; int cap;
    uint8_t *seq; int seqcap;
    uint64_t dkey[8192]; int dcount[8192]; int dslot[8192];
} ClipWork;

typedef struct {
    uint32_t off, len, strand, contig, rstart, rlen, pn;
    uint8_t *path;
} ClipSeg;

static inline uint32_t clip_idx_start(const ClipIndex *ix, uint32_t k) { return k == 0 ? 0 : ix->kstart[k - 1]; }
static inline uint32_t clip_idx_end(const ClipIndex *ix, uint32_t k) { return ix->kstart[k]; }

static void clip_index_free(ClipIndex *ix) {
    if (!ix) return;
    free(ix->kstart); free(ix->kpos); free(ix);
}

static ClipIndex *clip_index_build(const RefData *ref) {
    if (!ref || !ref->seq || ref->n_ref == 0 || ref->n_ref > 16) return NULL;
    ClipIndex *ix = (ClipIndex*)calloc(1, sizeof(ClipIndex));
    if (!ix) return NULL;
    ix->n_ref = ref->n_ref;
    ix->kstart = (uint32_t*)calloc(CLIP_NKEY, 4);
    if (!ix->kstart) { clip_index_free(ix); return NULL; }
    uint64_t total = 0;
    const uint32_t mask = CLIP_NKEY - 1;
    for (uint32_t c = 0; c < ref->n_ref; c++) {
        uint64_t L = ref->seq_len_arr[c];
        if (L > (1u << 28)) { clip_index_free(ix); return NULL; }
        const uint8_t *rs = ref->seq + ref->seq_off[c];
        uint32_t code = 0; int valid = 0;
        for (uint64_t i = 0; i < L; i++) {
            uint8_t b = b2_base_code(rs[i]);
            if (b < 4) { code = ((code << 2) | b) & mask; valid++; }
            else { valid = 0; code = 0; }
            if (valid >= CLIP_K) { ix->kstart[code]++; total++; }
        }
    }
    if (total > 0xFFFFFFFFULL) { clip_index_free(ix); return NULL; }
    uint32_t cur = 0;
    for (uint32_t k = 0; k < CLIP_NKEY; k++) { uint32_t cnt = ix->kstart[k]; ix->kstart[k] = cur; cur += cnt; }
    ix->kpos = (uint32_t*)malloc(4 * (size_t)(total ? total : 1));
    if (!ix->kpos) { clip_index_free(ix); return NULL; }
    for (uint32_t c = 0; c < ref->n_ref; c++) {
        uint64_t L = ref->seq_len_arr[c];
        const uint8_t *rs = ref->seq + ref->seq_off[c];
        uint32_t code = 0; int valid = 0;
        for (uint64_t i = 0; i < L; i++) {
            uint8_t b = b2_base_code(rs[i]);
            if (b < 4) { code = ((code << 2) | b) & mask; valid++; }
            else { valid = 0; code = 0; }
            if (valid >= CLIP_K) {
                uint32_t pos = (uint32_t)(i + 1 - CLIP_K);
                ix->kpos[ix->kstart[code]++] = (c << 28) | pos;
            }
        }
    }
    return ix;
}

static inline int clip_ref_base(const RefData *ref, uint32_t c, uint32_t pos) {
    if (!ref || c >= ref->n_ref || pos >= ref->seq_len_arr[c]) return 4;
    return b2_base_code(ref->seq[ref->seq_off[c] + pos]);
}

static ClipSegRes clip_align_banded(ClipWork *w, const RefData *ref, const uint8_t *seq, int n, int strand, uint32_t contig, int ref_start) {
    ClipSegRes res; memset(&res, 0, sizeof(res));
    if (n <= 0) return res;
    const int W = 2 * CLIP_BAND + 1;
    if (w->tb_cap < n * W) { w->tb_cap = n * W + 1024; w->tb = (int8_t*)realloc(w->tb, (size_t)w->tb_cap); }
    if (!w->tb) return res;
    int *prev = w->prev, *cur = w->cur;
    const int INF = 1000000;
    for (int d = -CLIP_BAND; d <= CLIP_BAND; d++) prev[d + CLIP_BAND] = (d >= 0) ? d : INF;
    for (int i = 1; i <= n; i++) {
        for (int d = -CLIP_BAND; d <= CLIP_BAND; d++) {
            int j = i + d; int best = INF; int8_t dir = 0;
            if (j - 1 >= 0) {
                int rb = clip_ref_base(ref, contig, (uint32_t)(ref_start + j - 1));
                int sb = seq[i - 1];
                int cost = (rb == sb) ? 0 : 1;
                if (prev[d + CLIP_BAND] < INF) { int v = prev[d + CLIP_BAND] + cost; if (v < best) { best = v; dir = 0; } }
            }
            if (d + 1 <= CLIP_BAND && prev[d + 1 + CLIP_BAND] < INF) { int v = prev[d + 1 + CLIP_BAND] + 1; if (v < best) { best = v; dir = 1; } }
            if (d - 1 >= -CLIP_BAND && cur[d - 1 + CLIP_BAND] < INF) { int v = cur[d - 1 + CLIP_BAND] + 1; if (v < best) { best = v; dir = 2; } }
            cur[d + CLIP_BAND] = best;
            w->tb[(size_t)(i - 1) * W + (d + CLIP_BAND)] = dir;
        }
        int *tmp = prev; prev = cur; cur = tmp;
    }
    int bestd = 0, bestv = INF;
    for (int d = -CLIP_BAND; d <= CLIP_BAND; d++) if (prev[d + CLIP_BAND] < bestv) { bestv = prev[d + CLIP_BAND]; bestd = d; }
    if (bestv >= INF) return res;
    int need = 2 * n + 2 * CLIP_BAND + 32;
    if (w->cap < need) {
        w->cap = need + 1024;
        w->ops = (uint8_t*)realloc(w->ops, (size_t)w->cap);
        w->rp = (int*)realloc(w->rp, sizeof(int) * (size_t)w->cap);
        w->sp = (int*)realloc(w->sp, sizeof(int) * (size_t)(w->cap + 1));
    }
    uint8_t *ops = w->ops; int *rp = w->rp;
    int i = n, d = bestd;
    int mm = 0, ins = 0, del = 0, match = 0;
    int cap = w->cap;
    int j = n + d;
    int np = 0;
    while (i > 0 || j > 0) {
        if (i == 0) break;
        int dir = w->tb[(size_t)(i - 1) * W + (d + CLIP_BAND)];
        if (dir == 0) {
            int rb = clip_ref_base(ref, contig, (uint32_t)(ref_start + j - 1)); int sb = seq[i - 1];
            int ismatch = (rb == sb); if (ismatch) match++; else mm++;
            if (np >= cap) {
                cap *= 2; w->cap = cap;
                w->ops = (uint8_t*)realloc(w->ops, (size_t)cap); ops = w->ops;
                w->rp = (int*)realloc(w->rp, sizeof(int) * (size_t)cap); rp = w->rp;
            }
            ops[np] = ismatch ? 0 : 1; rp[np] = ref_start + j - 1; np++;
            i--; j--;
        } else if (dir == 1) {
            if (np >= cap) {
                cap *= 2; w->cap = cap;
                w->ops = (uint8_t*)realloc(w->ops, (size_t)cap); ops = w->ops;
                w->rp = (int*)realloc(w->rp, sizeof(int) * (size_t)cap); rp = w->rp;
            }
            ops[np] = 3; rp[np] = ref_start + j; np++;
            ins++; i--; d = j - i;
        } else {
            if (np >= cap) {
                cap *= 2; w->cap = cap;
                w->ops = (uint8_t*)realloc(w->ops, (size_t)cap); ops = w->ops;
                w->rp = (int*)realloc(w->rp, sizeof(int) * (size_t)cap); rp = w->rp;
            }
            ops[np] = 2; rp[np] = ref_start + j - 1; np++;
            del++; j--; d = j - i;
        }
    }
    int m = np;
    for (int a = 0, b = m - 1; a < b; a++, b--) { uint8_t t = ops[a]; ops[a] = ops[b]; ops[b] = t; int tr = rp[a]; rp[a] = rp[b]; rp[b] = tr; }
    int *sp = w->sp;
    int si = 0;
    for (int k = 0; k < m; k++) { sp[k] = si; if (ops[k] == 0 || ops[k] == 1 || ops[k] == 3) si++; }
    sp[m] = si;
    int best_s = 0, best_e = 0, best_score = 0; int cur_s = 0, cur_score = 0;
    for (int k = 0; k < m; k++) {
        int wt = (ops[k] == 0) ? 1 : -4;
        if (cur_score + wt <= 0) { cur_score = 0; cur_s = k + 1; }
        else { cur_score += wt; if (cur_score > best_score) { best_score = cur_score; best_s = cur_s; best_e = k + 1; } }
    }
    int bm = 0, bmm = 0, bins = 0, bdel = 0, bref_s = 0, bref_e = 0; int have_ref = 0;
    for (int k = best_s; k < best_e; k++) {
        if (ops[k] == 0) { bm++; if (!have_ref) { bref_s = rp[k]; have_ref = 1; } bref_e = rp[k] + 1; }
        else if (ops[k] == 1) { bmm++; if (!have_ref) { bref_s = rp[k]; have_ref = 1; } bref_e = rp[k] + 1; }
        else if (ops[k] == 2) { bdel++; if (!have_ref) { bref_s = rp[k]; have_ref = 1; } bref_e = rp[k] + 1; }
        else { bins++; }
    }
    int seq_s = sp[best_s], seq_e = sp[best_e];
    res.ok = (best_e > best_s && have_ref);
    res.s = seq_s; res.e = seq_e; res.rstart = bref_s; res.rend = bref_e;
    res.matches = bm; res.mm = bmm; res.ins = bins; res.del = bdel; res.strand = strand; res.contig = (int)contig;
    if (res.ok) {
        int pn = best_e - best_s;
        res.path = (uint8_t*)malloc((size_t)pn + 1);
        if (!res.path) { res.ok = 0; return res; }
        res.path_n = pn;
        for (int k = 0; k < pn; k++) { uint8_t o = ops[best_s + k]; res.path[k] = (o == 0 || o == 1) ? 0 : (o == 2 ? 2 : 1); }
    }
    return res;
}

static int clip_seg_cmp(const void *a, const void *b) {
    const ClipSeg *x = (const ClipSeg*)a, *y = (const ClipSeg*)b;
    return (x->off > y->off) - (x->off < y->off);
}

static int clip_align_run(ClipWork *w, const RefData *ref, const ClipIndex *ix, const uint8_t *run, int rl, uint32_t run_off, ClipSeg **out, int *n_out, int *cap_out) {
    if (rl <= 0) return 0;
    int stack[128][2]; int sp_top = 0; stack[sp_top][0] = 0; stack[sp_top][1] = rl; sp_top++;
    while (sp_top > 0) {
        sp_top--; int lo = stack[sp_top][0], hi = stack[sp_top][1];
        int n = hi - lo;
        if (n < 16) continue;
        enum { DCAP = 8192 };
        for (int q = 0; q < DCAP; q++) w->dkey[q] = ~0ULL;
        int nc = 0;
        for (int strand = 0; strand < 2; strand++) {
            for (int t = lo; t + CLIP_K <= hi; t += 8) {
                uint32_t v = 0; int ok = 1;
                for (int q = 0; q < CLIP_K; q++) {
                    int b = strand ? (3 - (int)run[t + CLIP_K - 1 - q]) : (int)run[t + q];
                    if (b < 0 || b >= 4) { ok = 0; break; }
                    v = (v << 2) | (uint32_t)b;
                }
                if (!ok) continue;
                uint32_t st = clip_idx_start(ix, v), en = clip_idx_end(ix, v);
                uint32_t occ = en - st;
                if (occ == 0 || occ > 256) continue;
                int rcp = strand ? (rl - t - CLIP_K) : t;
                uint32_t step = occ > 16 ? occ / 16 : 1;
                for (uint32_t q = 0; q < occ; q += step) {
                    uint32_t pk = ix->kpos[st + q];
                    uint32_t cg = pk >> 28; uint32_t rp = pk & 0x0FFFFFFFu;
                    int d = (int)rp - rcp;
                    uint64_t key = ((uint64_t)strand << 63) | ((uint64_t)cg << 40) | (uint32_t)d;
                    uint32_t h = (uint32_t)((key * 11400714819323198485ULL) >> 51) & (DCAP - 1);
                    for (int pr = 0; pr < 32; pr++) {
                        if (w->dkey[h] == key) { w->dcount[h]++; break; }
                        if (w->dkey[h] == ~0ULL) { w->dkey[h] = key; w->dcount[h] = 1; w->dslot[nc++] = (int)h; break; }
                        h = (h + 1) & (DCAP - 1);
                    }
                }
            }
        }
        ClipSegRes bestseg; memset(&bestseg, 0, sizeof(bestseg));
        int bestscore = 0;
        for (int pass = 0; pass < 4 && nc > 0; pass++) {
            int bi = -1, bc = -1;
            for (int q = 0; q < nc; q++) { int sl = w->dslot[q]; if (w->dcount[sl] > bc) { bc = w->dcount[sl]; bi = q; } }
            if (bi < 0 || bc <= 0) break;
            int sl = w->dslot[bi];
            uint64_t key = w->dkey[sl];
            int strand = (int)(key >> 63);
            int d = (int)(key & 0xFFFFFFFFu);
            uint32_t cg = (uint32_t)((key >> 40) & 0xFF);
            w->dcount[sl] = -1;
            if (w->seqcap < n) { w->seqcap = n + 1024; w->seq = (uint8_t*)realloc(w->seq, (size_t)w->seqcap); }
            if (!w->seq) return -1;
            uint8_t *seq = w->seq; int ref_start;
            if (strand == 0) { memcpy(seq, run + lo, (size_t)n); ref_start = lo + d; }
            else { for (int q = 0; q < n; q++) seq[q] = (uint8_t)(3 - run[hi - 1 - q]); ref_start = (rl - hi) + d; }
            if (cg >= ref->n_ref) continue;
            if (ref_start < -CLIP_BAND || (int64_t)ref_start + n + CLIP_BAND > (int64_t)ref->seq_len_arr[cg]) continue;
            ClipSegRes sg = clip_align_banded(w, ref, seq, n, strand, cg, ref_start);
            if (!sg.ok) { free(sg.path); continue; }
            int run_a, run_b;
            if (strand == 0) { run_a = lo + sg.s; run_b = lo + sg.e; }
            else { run_a = hi - sg.e; run_b = hi - sg.s; }
            int slen = run_b - run_a;
            int tot = sg.matches + sg.mm + sg.ins + sg.del;
            int score = sg.matches - 4 * sg.mm - 4 * sg.ins - 4 * sg.del;
            if (slen >= 16 && tot > 0 && (double)sg.matches / tot >= 0.70 && score > bestscore) {
                free(bestseg.path);
                bestscore = score; bestseg = sg; bestseg.s = run_a; bestseg.e = run_b;
            } else free(sg.path);
        }
        if (bestseg.ok && bestscore > 0) {
            int slen = bestseg.e - bestseg.s;
            if (*n_out >= *cap_out) {
                *cap_out = *cap_out ? *cap_out * 2 : 256;
                *out = (ClipSeg*)realloc(*out, sizeof(ClipSeg) * (size_t)(*cap_out));
            }
            ClipSeg *ns = &(*out)[(*n_out)++];
            ns->off = run_off + (uint32_t)bestseg.s; ns->len = (uint32_t)slen;
            ns->strand = (uint32_t)bestseg.strand; ns->contig = (uint32_t)bestseg.contig;
            ns->rstart = (uint32_t)bestseg.rstart; ns->rlen = (uint32_t)(bestseg.rend - bestseg.rstart);
            ns->path = bestseg.path; ns->pn = (uint32_t)bestseg.path_n;
            bestseg.path = NULL;
            if (bestseg.s - lo >= 16 && sp_top < 126) { stack[sp_top][0] = lo; stack[sp_top][1] = bestseg.s; sp_top++; }
            if (hi - bestseg.e >= 16 && sp_top < 126) { stack[sp_top][0] = bestseg.e; stack[sp_top][1] = hi; sp_top++; }
            free(bestseg.path);
        } else {
            if (n > 64) {
                int mid = lo + n / 2;
                if (sp_top < 126) { stack[sp_top][0] = lo; stack[sp_top][1] = mid; sp_top++; }
                if (sp_top < 126) { stack[sp_top][0] = mid; stack[sp_top][1] = hi; sp_top++; }
            }
        }
    }
    return 0;
}

static int clip_encode_method2(Buf *out, const uint8_t *clip_raw, uint32_t total_clip, const ClipRun *runs, int n_runs, const RefData *ref, const ClipIndex *ix) {
    if (!ref || !ix || total_clip == 0) return 1;
    uint8_t *codes = (uint8_t*)malloc(total_clip);
    if (!codes) return -1;
    for (uint32_t i = 0; i < total_clip; i++) codes[i] = b2_nib_code(clip_raw[i]);
    ClipWork *w = (ClipWork*)calloc(1, sizeof(ClipWork));
    if (!w) { free(codes); return -1; }
    ClipSeg *segs = NULL; int nseg = 0, capseg = 0;
    for (int ri = 0; ri < n_runs; ri++) {
        if (runs[ri].len == 0) continue;
        if (clip_align_run(w, ref, ix, codes + runs[ri].off, (int)runs[ri].len, runs[ri].off, &segs, &nseg, &capseg) != 0) { free(codes); free(w->tb); free(w->ops); free(w->rp); free(w->sp); free(w->seq); free(w); free(segs); return -1; }
    }
    free(codes); free(w->tb); free(w->ops); free(w->rp); free(w->sp); free(w->seq); free(w);
    if (nseg == 0) { free(segs); return 1; }
    qsort(segs, (size_t)nseg, sizeof(ClipSeg), clip_seg_cmp);
    int kept = 0;
    for (int i = 0; i < nseg; i++) {
        if (segs[i].len >= CLIP_MINLEN) { if (kept != i) segs[kept] = segs[i]; kept++; }
        else free(segs[i].path);
    }
    if (kept == 0) { free(segs); return 1; }
    Buf lit_nibs; buf_init(&lit_nibs, total_clip);
    Buf meta; buf_init(&meta, (size_t)kept * 16 + 1024);
    int64_t *last_end = (int64_t*)calloc((size_t)ref->n_ref + 1, 8);
    uint32_t prev_end = 0;
    int err = 0;
    for (int i = 0; i < kept; i++) {
        ClipSeg *s = &segs[i];
        if (s->off < prev_end || s->off + s->len > total_clip || s->contig >= ref->n_ref || s->strand > 1) { err = 1; break; }
        uint32_t gap = s->off - prev_end;
        for (uint32_t pos = prev_end; pos < s->off; pos++) buf_put(&lit_nibs, clip_raw[pos]);
        buf_put_varint(&meta, gap); buf_put_varint(&meta, s->len); buf_put_varint(&meta, s->rlen);
        buf_put_varint(&meta, ((uint64_t)s->contig << 1) | s->strand);
        int64_t delta = (int64_t)s->rstart - last_end[s->contig];
        buf_put_varint(&meta, zigzag64(delta));
        last_end[s->contig] = (int64_t)s->rstart + s->rlen;
        prev_end = s->off + s->len;
    }
    if (!err) for (uint32_t pos = prev_end; pos < total_clip; pos++) buf_put(&lit_nibs, clip_raw[pos]);
    free(last_end);
    if (err) { buf_free(&lit_nibs); buf_free(&meta); for (int i = 0; i < kept; i++) free(segs[i].path); free(segs); return -1; }
    Buf litp; buf_init(&litp, (lit_nibs.len + 1) / 2 + 16);
    for (size_t i = 0; i < lit_nibs.len; i += 2) {
        uint8_t hi = lit_nibs.p[i];
        uint8_t lo = (i + 1 < lit_nibs.len) ? lit_nibs.p[i + 1] : 0;
        buf_put(&litp, (uint8_t)((hi << 4) | lo));
    }
    Buf litz; buf_init(&litz, 1024); Buf metaz; buf_init(&metaz, 1024);
    if (litp.len > 0 && zstd_comp(litp.p, litp.len, &litz, ZSTD_LEVEL) != 0) { err = 1; }
    if (!err && zstd_comp(meta.p, meta.len, &metaz, ZSTD_LEVEL) != 0) { err = 1; }
    Buf range; buf_init(&range, 1 << 16);
    uint32_t *recip = b2_recip_table(COUNT_LIMIT);
    uint32_t *ev_counts = (uint32_t*)calloc(20 * 4, 4);
    uint32_t *match_counts = (uint32_t*)calloc(2048, 4);
    uint32_t *mm_counts = (uint32_t*)calloc(5 * 8 * 64 * 8, 4);
    uint32_t *lit_counts = (uint32_t*)calloc(25 * 8 * 64 * 8, 4);
    if (!err) {
        BEnc ce; benc_init(&ce, &range);
        for (int i = 0; i < kept && !err; i++) {
            ClipSeg *s = &segs[i];
            const uint8_t *rseq = ref->seq + ref->seq_off[s->contig];
            uint64_t rlen_total = ref->seq_len_arr[s->contig];
            uint32_t seq_t = 0, ref_t = 0;
            int64_t rp = s->rstart;
            int prev_op = 3;
            uint32_t prev1 = 0, prev2 = 0, prev_mm = 0, prev2_mm = 0, prev_indel = 0;
            uint32_t mm_hist = 0; int last_mm_pos = -1000000;
            for (uint32_t col = 0; col < s->pn; col++) {
                int op = s->path[col];
                int forced = 0;
                if (seq_t == s->len) { op = 2; forced = 1; }
                else if (ref_t == s->rlen) { op = 1; forced = 1; }
                if (seq_t > s->len || ref_t > s->rlen) { err = 1; break; }
                if (!forced) {
                    int refbase = ((uint64_t)rp < rlen_total) ? b2_ref_code(rseq[rp]) : 4;
                    int ctx = prev_op * 5 + refbase;
                    benc_tree(&ce, ev_counts, (uint64_t)ctx * 4, 2, (uint32_t)op, recip, COUNT_LIMIT);
                }
                if (op == 0) {
                    uint32_t seq_pos_orig = s->strand ? (s->off + s->len - 1 - seq_t) : (s->off + seq_t);
                    uint8_t nib = clip_raw[seq_pos_orig];
                    uint32_t bcode = b2_nib_code(nib);
                    if (s->strand && bcode < 4) bcode = 3 - bcode;
                    int refbase = ((uint64_t)rp < rlen_total) ? b2_ref_code(rseq[rp]) : 4;
                    if (refbase < 4) {
                        int mm8 = __builtin_popcount(mm_hist & 255); if (mm8 > 7) mm8 = 7;
                        int dist = (int)seq_t - last_mm_pos;
                        int dist_b = dist <= 0 ? 0 : (dist == 1 ? 1 : (dist <= 3 ? 2 : (dist <= 7 ? 3 : (dist <= 15 ? 4 : (dist <= 31 ? 5 : (dist <= 63 ? 6 : 7))))));
                        uint32_t base_ctx = ((prev_mm * 2 + prev2_mm) * 2 + prev_indel) * 4 + (uint32_t)refbase;
                        uint32_t ctx = (base_ctx * 8 + (uint32_t)mm8) * 8 + (uint32_t)dist_b;
                        uint8_t is_mm = (bcode == (uint32_t)refbase) ? 0 : 1;
                        uint32_t p = model_prob(match_counts, ctx, recip);
                        benc_bit(&ce, p, is_mm); model_update(match_counts, ctx, is_mm, COUNT_LIMIT);
                        prev2_mm = prev_mm; prev_indel = 0;
                        mm_hist = (mm_hist << 1) | (uint32_t)is_mm;
                        if (is_mm == 0) { prev_mm = 0; prev2 = prev1; prev1 = (uint32_t)refbase; }
                        else {
                            prev_mm = 1; last_mm_pos = (int)seq_t;
                            uint32_t rbm1 = (rp > 0) ? b2_ref_code(rseq[rp - 1]) : 4;
                            uint32_t rbp1 = (rp + 1 < (int64_t)rlen_total) ? b2_ref_code(rseq[rp + 1]) : 4;
                            int refk3 = (rbm1 < 4 && rbp1 < 4) ? (int)((rbm1 * 4 + (uint32_t)refbase) * 4 + rbp1) : 64;
                            uint64_t base = ((uint64_t)(refbase * 8) * 64 + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                            benc_tree(&ce, mm_counts, base, 3, bcode, recip, COUNT_LIMIT);
                            if (bcode == 4) benc_raw_bits(&ce, nib, 4);
                            prev2 = prev1; prev1 = bcode;
                        }
                    } else {
                        uint32_t lctx = prev2 * 5 + prev1;
                        uint64_t base = (((uint64_t)(lctx * 8) * 64) + 0) * 8;
                        benc_tree(&ce, lit_counts, base, 3, bcode, recip, COUNT_LIMIT);
                        if (bcode == 4) benc_raw_bits(&ce, nib, 4);
                        prev2 = prev1; prev1 = bcode; prev_mm = 0;
                    }
                    rp++; seq_t++; ref_t++;
                } else if (op == 1) {
                    uint32_t seq_pos_orig = s->strand ? (s->off + s->len - 1 - seq_t) : (s->off + seq_t);
                    uint8_t nib = clip_raw[seq_pos_orig];
                    uint32_t bcode = b2_nib_code(nib);
                    if (s->strand && bcode < 4) bcode = 3 - bcode;
                    int refbase = ((uint64_t)rp < rlen_total) ? b2_ref_code(rseq[rp]) : 4;
                    uint32_t rbm1 = (rp > 0) ? b2_ref_code(rseq[rp - 1]) : 4;
                    uint32_t rbp1 = (rp + 1 < (int64_t)rlen_total) ? b2_ref_code(rseq[rp + 1]) : 4;
                    int refk3 = (rbm1 < 4 && refbase < 4 && rbp1 < 4) ? (int)((rbm1 * 4 + (uint32_t)refbase) * 4 + rbp1) : 64;
                    uint32_t lctx = prev2 * 5 + prev1;
                    uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                    benc_tree(&ce, lit_counts, base, 3, bcode, recip, COUNT_LIMIT);
                    if (bcode == 4) benc_raw_bits(&ce, nib, 4);
                    prev2 = prev1; prev1 = bcode;
                    seq_t++;
                } else {
                    rp++; ref_t++; prev_indel = 1;
                }
                prev_op = op;
            }
            if (seq_t != s->len || ref_t != s->rlen) err = 1;
        }
        benc_finish(&ce);
    }
    if (!err) {
        buf_init(out, 28 + range.len + metaz.len + litz.len);
        buf_put_u32(out, total_clip);
        buf_put_u32(out, (uint32_t)kept);
        buf_put_u32(out, (uint32_t)range.len);
        buf_put_u32(out, (uint32_t)meta.len);
        buf_put_u32(out, (uint32_t)metaz.len);
        buf_put_u32(out, (uint32_t)litp.len);
        buf_put_u32(out, (uint32_t)litz.len);
        buf_putn(out, range.p, range.len);
        buf_putn(out, metaz.p, metaz.len);
        buf_putn(out, litz.p, litz.len);
    }
    free(recip); free(ev_counts); free(match_counts); free(mm_counts); free(lit_counts);
    buf_free(&range); buf_free(&litz); buf_free(&metaz); buf_free(&litp); buf_free(&meta); buf_free(&lit_nibs);
    for (int i = 0; i < kept; i++) free(segs[i].path);
    free(segs);
    return err ? -1 : 0;
}

typedef struct {
    uint32_t off, len, strand, contig, rstart, rlen;
} ClipDecSeg;

static int clip_decode_method2(const uint8_t *p, size_t plen, const RefData *rp, uint32_t expect_packed, uint8_t **out_buf, size_t *out_len) {
    if (!rp || plen < 28) return -1;
    uint32_t total_clip = rd_u32(p, 0);
    uint32_t nseg = rd_u32(p, 4);
    uint32_t range_len = rd_u32(p, 8);
    uint32_t meta_raw_len = rd_u32(p, 12);
    uint32_t meta_z_len = rd_u32(p, 16);
    uint32_t lit_raw_len = rd_u32(p, 20);
    uint32_t lit_z_len = rd_u32(p, 24);
    if ((uint64_t)28 + range_len + meta_z_len + lit_z_len != plen) return -1;
    if ((total_clip + 1) / 2 != expect_packed) return -1;
    if (total_clip > (1u << 30) || nseg > total_clip / 16 + 2) return -1;
    if (meta_raw_len > (1u << 26) || lit_raw_len > (1u << 28)) return -1;
    const uint8_t *range_p = p + 28;
    const uint8_t *meta_z = range_p + range_len;
    const uint8_t *lit_z = meta_z + meta_z_len;
    uint8_t *meta = (uint8_t*)malloc(meta_raw_len ? meta_raw_len : 1);
    uint8_t *lit = (uint8_t*)malloc(lit_raw_len ? lit_raw_len : 1);
    uint8_t *clip_buf = (uint8_t*)calloc((size_t)expect_packed + 1, 1);
    ClipDecSeg *segs = (ClipDecSeg*)malloc(sizeof(ClipDecSeg) * (nseg ? nseg : 1));
    uint32_t *recip = b2_recip_table(COUNT_LIMIT);
    uint32_t *ev_counts = (uint32_t*)calloc(20 * 4, 4);
    uint32_t *match_counts = (uint32_t*)calloc(2048, 4);
    uint32_t *mm_counts = (uint32_t*)calloc(5 * 8 * 64 * 8, 4);
    uint32_t *lit_counts = (uint32_t*)calloc(25 * 8 * 64 * 8, 4);
    int64_t *last_end = (int64_t*)calloc((size_t)rp->n_ref + 1, 8);
    int rc = -1;
    if (!meta || !lit || !clip_buf || !segs || !recip || !ev_counts || !match_counts || !mm_counts || !lit_counts || !last_end) goto done;
    if (meta_raw_len) { if (meta_z_len == 0 || ZSTD_decompress(meta, meta_raw_len, meta_z, meta_z_len) != meta_raw_len) goto done; }
    else if (meta_z_len != 0) goto done;
    if (lit_raw_len) { if (lit_z_len == 0 || ZSTD_decompress(lit, lit_raw_len, lit_z, lit_z_len) != lit_raw_len) goto done; }
    else if (lit_z_len != 0) goto done;
    {
        Rd mr = { meta, meta_raw_len, 0, 0 };
        uint64_t prev_end = 0, sum_len = 0;
        for (uint32_t i = 0; i < nseg; i++) {
            uint64_t gap = rd_varint(&mr), len = rd_varint(&mr), rlen = rd_varint(&mr), cs = rd_varint(&mr);
            int64_t delta = unzigzag64(rd_varint(&mr));
            if (mr.err) goto done;
            uint64_t contig = cs >> 1; uint64_t strand = cs & 1;
            if (strand > 1 || contig >= rp->n_ref || len == 0 || rlen == 0 || len > 0x7FFFFFFFULL || rlen > 0x7FFFFFFFULL) goto done;
            uint64_t off = prev_end + gap;
            if (off < prev_end || off + len > total_clip) goto done;
            int64_t rstart = last_end[contig] + delta;
            if (rstart < 0 || (uint64_t)rstart + rlen > rp->seq_len_arr[contig]) goto done;
            last_end[contig] = rstart + (int64_t)rlen;
            segs[i].off = (uint32_t)off; segs[i].len = (uint32_t)len; segs[i].rlen = (uint32_t)rlen;
            segs[i].strand = (uint32_t)strand; segs[i].contig = (uint32_t)contig; segs[i].rstart = (uint32_t)rstart;
            prev_end = off + len; sum_len += len;
        }
        if (mr.pos != meta_raw_len || prev_end > total_clip) goto done;
        uint64_t lit_count = (uint64_t)total_clip - sum_len;
        if ((lit_count + 1) / 2 != lit_raw_len) goto done;
        BDec rd; bdec_init(&rd, range_p, range_len);
        uint64_t lit_pos = 0, fill_pos = 0;
        #define CLIP_PUT_NIB(pos, nib) do { uint32_t _bi = (uint32_t)(pos) >> 1; if (((pos) & 1) == 0) clip_buf[_bi] = (uint8_t)((clip_buf[_bi] & 0x0F) | (((nib) & 15) << 4)); else clip_buf[_bi] = (uint8_t)((clip_buf[_bi] & 0xF0) | ((nib) & 15)); } while(0)
        for (uint32_t si = 0; si < nseg; si++) {
            ClipDecSeg *s = &segs[si];
            for (uint64_t pos = fill_pos; pos < s->off; pos++) {
                if (lit_pos >= lit_count) goto segdone;
                uint8_t nib = (lit[lit_pos >> 1] >> ((lit_pos & 1) ? 0 : 4)) & 15;
                lit_pos++;
                CLIP_PUT_NIB(pos, nib);
            }
            const uint8_t *rseq = rp->seq + rp->seq_off[s->contig];
            uint64_t rlen_total = rp->seq_len_arr[s->contig];
            uint32_t seq_t = 0, ref_t = 0;
            int64_t rpos = (int64_t)s->rstart;
            int prev_op = 3;
            uint32_t prev1 = 0, prev2 = 0, prev_mm = 0, prev2_mm = 0, prev_indel = 0;
            uint32_t mm_hist = 0; int last_mm_pos = -1000000;
            while (seq_t < s->len || ref_t < s->rlen) {
                int op;
                if (seq_t == s->len) op = 2;
                else if (ref_t == s->rlen) op = 1;
                else {
                    int refbase = ((uint64_t)rpos < rlen_total) ? b2_ref_code(rseq[rpos]) : 4;
                    int ctx = prev_op * 5 + refbase;
                    op = (int)bdec_tree(&rd, ev_counts, (uint64_t)ctx * 4, 2, recip, COUNT_LIMIT);
                    if (op > 2) goto segdone;
                }
                if (op == 0) {
                    uint32_t refbase = ((uint64_t)rpos < rlen_total) ? b2_ref_code(rseq[rpos]) : 4;
                    uint32_t bcode = 0; uint8_t raw_nib = 0;
                    if (refbase < 4) {
                        int mm8 = __builtin_popcount(mm_hist & 255); if (mm8 > 7) mm8 = 7;
                        int dist = (int)seq_t - last_mm_pos;
                        int dist_b = dist <= 0 ? 0 : (dist == 1 ? 1 : (dist <= 3 ? 2 : (dist <= 7 ? 3 : (dist <= 15 ? 4 : (dist <= 31 ? 5 : (dist <= 63 ? 6 : 7))))));
                        uint32_t base_ctx = ((prev_mm * 2 + prev2_mm) * 2 + prev_indel) * 4 + refbase;
                        uint32_t ctx = (base_ctx * 8 + (uint32_t)mm8) * 8 + (uint32_t)dist_b;
                        uint8_t is_mm = bdec_bit(&rd, model_prob(match_counts, ctx, recip));
                        model_update(match_counts, ctx, is_mm, COUNT_LIMIT);
                        prev2_mm = prev_mm; prev_indel = 0;
                        mm_hist = (mm_hist << 1) | (uint32_t)is_mm;
                        if (is_mm == 0) { bcode = refbase; prev_mm = 0; prev2 = prev1; prev1 = refbase; }
                        else {
                            prev_mm = 1; last_mm_pos = (int)seq_t;
                            uint32_t rbm1 = (rpos > 0) ? b2_ref_code(rseq[rpos - 1]) : 4;
                            uint32_t rbp1 = (rpos + 1 < (int64_t)rlen_total) ? b2_ref_code(rseq[rpos + 1]) : 4;
                            int refk3 = (rbm1 < 4 && rbp1 < 4) ? (int)((rbm1 * 4 + refbase) * 4 + rbp1) : 64;
                            uint64_t base = ((uint64_t)(refbase * 8) * 64 + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                            bcode = bdec_tree(&rd, mm_counts, base, 3, recip, COUNT_LIMIT);
                            if (bcode > 4) goto segdone;
                            if (bcode == 4) raw_nib = (uint8_t)bdec_raw_bits(&rd, 4);
                            prev2 = prev1; prev1 = bcode;
                        }
                    } else {
                        uint32_t lctx = prev2 * 5 + prev1;
                        uint64_t base = (((uint64_t)(lctx * 8) * 64) + 0) * 8;
                        bcode = bdec_tree(&rd, lit_counts, base, 3, recip, COUNT_LIMIT);
                        if (bcode > 4) goto segdone;
                        if (bcode == 4) raw_nib = (uint8_t)bdec_raw_bits(&rd, 4);
                        prev2 = prev1; prev1 = bcode; prev_mm = 0;
                    }
                    uint8_t nib = (bcode == 4) ? raw_nib : b2_code_nib((uint8_t)(s->strand ? (3 - (int)bcode) : (int)bcode));
                    uint32_t pos = s->strand ? (s->off + s->len - 1 - seq_t) : (s->off + seq_t);
                    CLIP_PUT_NIB(pos, nib);
                    rpos++; seq_t++; ref_t++;
                } else if (op == 1) {
                    uint32_t refbase = ((uint64_t)rpos < rlen_total) ? b2_ref_code(rseq[rpos]) : 4;
                    uint32_t rbm1 = (rpos > 0) ? b2_ref_code(rseq[rpos - 1]) : 4;
                    uint32_t rbp1 = (rpos + 1 < (int64_t)rlen_total) ? b2_ref_code(rseq[rpos + 1]) : 4;
                    int refk3 = (rbm1 < 4 && refbase < 4 && rbp1 < 4) ? (int)((rbm1 * 4 + refbase) * 4 + rbp1) : 64;
                    uint32_t lctx = prev2 * 5 + prev1;
                    uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                    uint32_t bcode = bdec_tree(&rd, lit_counts, base, 3, recip, COUNT_LIMIT);
                    if (bcode > 4) goto segdone;
                    uint8_t raw_nib = (bcode == 4) ? (uint8_t)bdec_raw_bits(&rd, 4) : 0;
                    uint8_t nib = (bcode == 4) ? raw_nib : b2_code_nib((uint8_t)(s->strand ? (3 - (int)bcode) : (int)bcode));
                    uint32_t pos = s->strand ? (s->off + s->len - 1 - seq_t) : (s->off + seq_t);
                    CLIP_PUT_NIB(pos, nib);
                    prev2 = prev1; prev1 = bcode; seq_t++;
                } else {
                    rpos++; ref_t++; prev_indel = 1;
                }
                prev_op = op;
                if (seq_t > s->len || ref_t > s->rlen) goto segdone;
            }
            fill_pos = s->off + s->len;
        }
        for (uint64_t pos = fill_pos; pos < total_clip; pos++) {
            if (lit_pos >= lit_count) goto segdone;
            uint8_t nib = (lit[lit_pos >> 1] >> ((lit_pos & 1) ? 0 : 4)) & 15;
            lit_pos++;
            CLIP_PUT_NIB(pos, nib);
        }
        if (lit_pos != lit_count || rd.over) goto segdone;
        #undef CLIP_PUT_NIB
        *out_buf = clip_buf; *out_len = expect_packed;
        clip_buf = NULL;
        rc = 0;
    }
segdone:
done:
    free(meta); free(lit); free(clip_buf); free(segs);
    free(recip); free(ev_counts); free(match_counts); free(mm_counts); free(lit_counts); free(last_end);
    return rc;
}

// ---------- encode block ----------
static int any_ref_map(const uint16_t *rm, uint32_t n) { for (uint32_t i = 0; i < n; i++) if (rm[i] != 0xFFFF) return 1; return 0; }

static int bamz2_encode_block_ex(const Model *m, const uint8_t *raw, size_t raw_len, const RefData *ref, Buf *pay, int rec_base) {
    uint64_t hdr_len = b2_bam_header_len(raw, raw_len);
    int has_header = hdr_len > 0;
    Rec *recs = NULL; uint32_t *cigs = NULL; uint32_t ncig = 0;
    int n_recs = b2_parse_records(raw, raw_len, hdr_len, &recs, &cigs, &ncig);
    if (n_recs < 0) return -1;
    int use_ref = (ref && ref->hash != 0 && ref->n_map > 0 && any_ref_map(ref->ref_map, ref->n_map));
    uint32_t *recip = b2_recip_table(COUNT_LIMIT);
    // ---- NAMES ----
    Buf names_sec; buf_init(&names_sec, 1024);
    uint32_t *name_idx = (uint32_t*)malloc(4 * (n_recs + 1));
    int n_names = 0;
    {
        uint64_t cap = 16; while (cap < (uint64_t)n_recs * 2 + 16) cap <<= 1;
        uint32_t *table = (uint32_t*)malloc(4 * cap); memset(table, 0xFF, 4 * cap);
        Buf blob; buf_init(&blob, (size_t)n_recs * 40);
        uint32_t *noff = (uint32_t*)malloc(4 * (n_recs + 1)), *nlen = (uint32_t*)malloc(4 * (n_recs + 1));
        uint8_t *nkind = (uint8_t*)malloc(n_recs + 1);
        for (int i = 0; i < n_recs; i++) {
            const uint8_t *nm = raw + recs[i].name_off; uint32_t nl = recs[i].name_len;
            uint64_t h = b2_xxh64(nm, nl); uint64_t slot = h & (cap - 1); uint64_t probe = slot; uint32_t found = 0xFFFFFFFFu;
            for (;;) {
                uint32_t e = table[probe]; if (e == 0xFFFFFFFFu) break;
                if (nlen[e] == nl && memcmp(blob.p + noff[e], nm, nl) == 0) { found = e; break; }
                probe = (probe + 1) & (cap - 1);
            }
            if (found == 0xFFFFFFFFu) {
                uint32_t idx = (uint32_t)n_names++;
                noff[idx] = (uint32_t)blob.len; nlen[idx] = nl; nkind[idx] = is_uuid_name(nm, nl) ? 0 : 1;
                buf_putn(&blob, nm, nl); table[probe] = idx; name_idx[i] = idx;
            } else name_idx[i] = found;
        }
        {
            uint64_t n_kind0 = 0; int uuid_fixed = 1;
            for (int j = 0; j < n_names; j++) if (nkind[j] == 0) {
                uint8_t u[16]; uuid_to_bytes(blob.p + noff[j], u);
                if ((u[6] >> 4) != 4 || (u[8] >> 6) != 2) uuid_fixed = 0;
                n_kind0++;
            }
            buf_put_varint(&names_sec, (uint64_t)n_names);
            buf_put(&names_sec, (uint8_t)(uuid_fixed ? 1 : 0));
            size_t kind_bytes = ((size_t)n_names + 7) / 8;
            uint8_t *kindbuf = (uint8_t*)calloc(kind_bytes ? kind_bytes : 1, 1);
            for (int j = 0; j < n_names; j++) if (nkind[j] == 1) kindbuf[j >> 3] |= (uint8_t)(1u << (j & 7));
            buf_putn(&names_sec, kindbuf, kind_bytes); free(kindbuf);
            int nbits = uuid_fixed ? 122 : 128;
            BitWr bw; if (bw_init(&bw, (size_t)n_kind0 * (size_t)nbits + 16) != 0) return -1;
            for (int j = 0; j < n_names; j++) if (nkind[j] == 0) {
                uint8_t u[16]; uuid_to_bytes(blob.p + noff[j], u);
                for (int bi = 0; bi < 16; bi++) {
                    if (uuid_fixed && bi == 6) bw_put(&bw, u[bi] & 15, 4);
                    else if (uuid_fixed && bi == 8) bw_put(&bw, u[bi] & 63, 6);
                    else bw_put(&bw, u[bi], 8);
                }
            }
            size_t ubytes = (bw.nbits + 7) / 8;
            buf_putn(&names_sec, bw.p, ubytes); free(bw.p);
            for (int j = 0; j < n_names; j++) if (nkind[j] == 1) { buf_put_varint(&names_sec, nlen[j]); buf_putn(&names_sec, blob.p + noff[j], nlen[j]); }
        }
        free(table); buf_free(&blob); free(noff); free(nlen); free(nkind);
    }
    // ---- META (v5 columnar) ----
    Buf meta; buf_init(&meta, (size_t)n_recs * 24);
    meta_encode_col(&meta, recs, n_recs, name_idx);
    // ---- supplementary/secondary SEQ+QUAL dedupe plan ----
    DedupEnt *dedup = NULL; int n_dedup = 0, cap_dedup = 0;
    uint8_t *is_dedup = (uint8_t*)calloc(n_recs + 1, 1);
    uint8_t *skip_qual = (uint8_t*)calloc(n_recs + 1, 1);
    uint8_t *md_force = NULL;
    if (g_gdedup) {
        md_force = (uint8_t*)calloc(n_recs + 1, 1);
        for (int j = 0; j < g_gdedup_n; j++) {
            uint32_t gr = g_gdedup[j].rec, gp = g_gdedup[j].prim;
            if (gr >= (uint32_t)rec_base && gr < (uint32_t)(rec_base + n_recs)) {
                int li = (int)(gr - (uint32_t)rec_base);
                is_dedup[li] = 1;
                if (g_gdedup[j].flags & 2) skip_qual[li] = 1;
                if (!(gp >= (uint32_t)rec_base && gp < (uint32_t)(rec_base + n_recs))) md_force[li] = 1;
            }
        }
    } else {
        int *prim_of_name = (int*)malloc(4 * (n_names + 1));
        for (int j = 0; j < n_names; j++) prim_of_name[j] = -1;
        for (int i = 0; i < n_recs; i++) {
            const Rec *r = &recs[i];
            if (!(r->flag & 0x900) && r->l_seq > 0) { uint32_t ni = name_idx[i]; if (prim_of_name[ni] < 0) prim_of_name[ni] = i; }
        }
        for (int i = 0; i < n_recs; i++) {
            const Rec *r = &recs[i];
            if (!(r->flag & 0x900) || r->l_seq == 0) continue;
            int p = prim_of_name[name_idx[i]]; if (p < 0 || p == i) continue;
            const Rec *pr = &recs[p]; uint32_t Lp = pr->l_seq, Ls = r->l_seq;
            if (Ls > Lp) continue;
            uint32_t h = 0;
            for (int j = 0; j < r->n_cig; j++) { uint32_t c = cigs[r->cig_off + j]; if ((c & 15) == 5) h += c >> 4; else break; }
            if (h > Lp || Ls > Lp - h) continue;
            if (Ls & 1) { uint8_t last = raw[r->seq_off + (Ls - 1) / 2]; if ((last & 15) != 0) continue; }
            int rc = ((r->flag & 16) != 0) != ((pr->flag & 16) != 0);
            uint32_t off = rc ? (Lp - h - Ls) : h;
            int ok = 1;
            for (uint32_t t = 0; t < Ls && ok; t++) {
                uint8_t ni = (t & 1) ? (raw[r->seq_off + (t >> 1)] & 15) : (raw[r->seq_off + (t >> 1)] >> 4);
                uint32_t pt = rc ? (off + Ls - 1 - t) : (off + t);
                uint8_t np = (pt & 1) ? (raw[pr->seq_off + (pt >> 1)] & 15) : (raw[pr->seq_off + (pt >> 1)] >> 4);
                if (rc) np = b2_comp_nib(np);
                if (ni != np) ok = 0;
            }
            if (!ok) continue;
            int qm = 1;
            for (uint32_t t = 0; t < Ls; t++) {
                uint32_t pt = rc ? (off + Ls - 1 - t) : (off + t);
                if (raw[r->qual_off + t] != raw[pr->qual_off + pt]) { qm = 0; break; }
            }
            if (n_dedup >= cap_dedup) { cap_dedup = cap_dedup ? cap_dedup * 2 : 64; dedup = (DedupEnt*)realloc(dedup, sizeof(DedupEnt) * cap_dedup); }
            dedup[n_dedup++] = (DedupEnt){(uint32_t)i, (uint32_t)p, off, (uint8_t)((rc ? 1 : 0) | (qm ? 2 : 0))};
            is_dedup[i] = 1; if (qm) skip_qual[i] = 1;
        }
        free(prim_of_name);
    }
    free(name_idx);
    // ---- CIGAR (v5 op-first, op2 context, skip last query length, adaptive mantissa) ----
    Buf cigar_sec; buf_init(&cigar_sec, 1 << 16);
    uint64_t total_cig = 0;
    {
        int skip_ok = 1;
        for (int i = 0; i < n_recs && skip_ok; i++) {
            const Rec *r = &recs[i];
            if (r->l_seq == 0) continue;
            uint64_t qsum = 0; int lastq = -1; uint32_t lastlen = 0;
            for (int j = 0; j < r->n_cig; j++) {
                uint32_t c = cigs[r->cig_off + j]; uint32_t op = c & 15, len = c >> 4;
                if (op == 0 || op == 1 || op == 4 || op == 7 || op == 8) { qsum += len; lastq = j; lastlen = len; }
            }
            if (qsum != r->l_seq) skip_ok = 0;
            if (lastq < 0 || lastlen == 0) skip_ok = 0;
        }
        buf_put(&cigar_sec, (uint8_t)(skip_ok ? 1 : 0));
        BEnc ce; benc_init(&ce, &cigar_sec);
        uint32_t *op_counts = (uint32_t*)calloc(4096, 4);
        uint32_t *len_counts = (uint32_t*)calloc(1536, 4);
        uint32_t *esc_counts = (uint32_t*)calloc(6 * 32, 4);
        uint32_t *mant_counts = (uint32_t*)calloc(6 * 32 * 5, 4);
        for (int i = 0; i < n_recs; i++) {
            const Rec *r = &recs[i];
            uint32_t prev_op = 15, prev2_op = 15;
            for (int j = 0; j < r->n_cig; j++) {
                uint32_t op = cigs[r->cig_off + j] & 15;
                benc_tree(&ce, op_counts, ((uint64_t)prev_op * 16 + prev2_op) * 16, 4, op, recip, COUNT_LIMIT);
                prev2_op = prev_op; prev_op = op;
                total_cig++;
            }
        }
        for (int i = 0; i < n_recs; i++) {
            const Rec *r = &recs[i];
            int lastq = -1;
            if (skip_ok && r->l_seq > 0) for (int j = 0; j < r->n_cig; j++) { uint32_t op = cigs[r->cig_off + j] & 15; if (op == 0 || op == 1 || op == 4 || op == 7 || op == 8) lastq = j; }
            for (int j = 0; j < r->n_cig; j++) {
                if (skip_ok && r->l_seq > 0 && j == lastq) continue;
                uint32_t c = cigs[r->cig_off + j]; uint32_t op = c & 15, len = c >> 4;
                uint32_t oc = b2_op_class(op);
                if (len >= 1 && len <= 255) benc_tree(&ce, len_counts, oc * 256, 8, len - 1, recip, COUNT_LIMIT);
                else {
                    benc_tree(&ce, len_counts, oc * 256, 8, 255, recip, COUNT_LIMIT);
                    uint32_t bl = len == 0 ? 0 : (uint32_t)(32 - __builtin_clz(len));
                    benc_tree(&ce, esc_counts, oc * 32, 5, bl, recip, COUNT_LIMIT);
                    if (bl > 1) {
                        int nm = (int)bl - 1 < 4 ? (int)bl - 1 : 4;
                        for (int b = 0; b < nm; b++) {
                            uint8_t bit = (uint8_t)((len >> (bl - 2 - b)) & 1);
                            uint64_t idx = ((uint64_t)(oc * 32 + bl) * 5 + b);
                            uint32_t p = model_prob(mant_counts, idx, recip);
                            benc_bit(&ce, p, bit); model_update(mant_counts, idx, bit, COUNT_LIMIT);
                        }
                        int rem = (int)bl - 1 - nm;
                        if (rem > 0) benc_raw_bits(&ce, len & ((1ULL << rem) - 1), rem);
                    }
                }
            }
        }
        benc_finish(&ce);
        free(op_counts); free(len_counts); free(esc_counts); free(mant_counts);
    }
    // ---- SEQ ----
    uint64_t total_seq_bytes = 0;
    for (int i = 0; i < n_recs; i++) total_seq_bytes += ((uint64_t)recs[i].l_seq + 1) / 2;
    Buf seq_sec; buf_init(&seq_sec, 1 << 16);
    uint8_t seq_method = METHOD_ZSTD;
    uint32_t *pad_idx = NULL, *pad_val = NULL; int n_pad = 0;
    {
        pad_idx = (uint32_t*)malloc(4 * (n_recs + 1)); pad_val = (uint32_t*)malloc(4 * (n_recs + 1));
        if (use_ref) {
            seq_method = METHOD_RANGE;
            BEnc se; benc_init(&se, &seq_sec);
            uint32_t *match_counts = (uint32_t*)calloc(2048, 4);
            uint32_t *mm_counts = (uint32_t*)calloc(5 * 8 * 64 * 8, 4);
            uint32_t *lit_counts = (uint32_t*)calloc(25 * 8 * 64 * 8, 4);
            Buf clip_raw; buf_init(&clip_raw, 1 << 16);
            ClipRun *clip_runs = NULL; int n_clip_runs = 0, cap_clip_runs = 0;
            #define SEQ_FAIL_CLEAN do { fprintf(stderr, "SEQ sp>=L rec %d L %u sp %u\n", i, L, sp); free(match_counts); free(mm_counts); free(lit_counts); free(pad_idx); free(pad_val); free(recs); free(cigs); free(recip); buf_free(&names_sec); buf_free(&meta); buf_free(&cigar_sec); buf_free(&seq_sec); buf_free(&clip_raw); free(clip_runs); return -1; } while(0)
            for (int i = 0; i < n_recs; i++) {
                const Rec *r = &recs[i]; uint32_t L = r->l_seq; if (L == 0) continue;
                if (is_dedup[i]) continue;
                uint16_t contig = (ref && r->ref_id >= 0 && (uint32_t)r->ref_id < ref->n_map) ? ref->ref_map[r->ref_id] : 0xFFFF;
                int valid_ref = (contig != 0xFFFF && r->pos >= 0);
                uint64_t roff = valid_ref ? ref->seq_off[contig] : 0, rlen = valid_ref ? ref->seq_len_arr[contig] : 0;
                int64_t rp = valid_ref ? r->pos : 0; uint32_t sp = 0, prev1 = 0, prev2 = 0, prev_mm = 0, prev2_mm = 0, prev_indel = 0;
                uint32_t mm_hist = 0; int last_mm_pos = -1000000;
                for (int j = 0; j < r->n_cig; j++) {
                    uint32_t c = cigs[r->cig_off + j]; uint32_t op = c & 15, len = c >> 4;
                    if (op == 0 || op == 7 || op == 8) {
                        for (uint32_t k = 0; k < len; k++) {
                            if (sp >= L) SEQ_FAIL_CLEAN;
                            uint8_t nib = (sp & 1) ? (raw[r->seq_off + (sp >> 1)] & 15) : (raw[r->seq_off + (sp >> 1)] >> 4);
                            uint32_t bcode = b2_nib_code(nib);
                            int use_r = valid_ref && (uint64_t)rp < rlen;
                            uint32_t rcode = use_r ? b2_ref_code(ref->seq[roff + rp]) : 4;
                            if (use_r && rcode != 4) {
                                int mm8 = __builtin_popcount(mm_hist & 255); if (mm8 > 7) mm8 = 7;
                                int dist = (int)sp - last_mm_pos; int dist_b = dist <= 0 ? 0 : (dist == 1 ? 1 : (dist <= 3 ? 2 : (dist <= 7 ? 3 : (dist <= 15 ? 4 : (dist <= 31 ? 5 : (dist <= 63 ? 6 : 7))))));
                                uint32_t base_ctx = ((prev_mm * 2 + prev2_mm) * 2 + prev_indel) * 4 + rcode;
                                uint32_t ctx = (base_ctx * 8 + mm8) * 8 + dist_b;
                                uint32_t p = model_prob(match_counts, ctx, recip);
                                uint8_t is_mm = bcode == rcode ? 0 : 1;
                                benc_bit(&se, p, is_mm); model_update(match_counts, ctx, is_mm, COUNT_LIMIT);
                                prev2_mm = prev_mm; prev_indel = 0;
                                mm_hist = (mm_hist << 1) | (uint32_t)is_mm;
                                if (is_mm == 0) { prev_mm = 0; prev2 = prev1; prev1 = rcode; }
                                else {
                                    prev_mm = 1; last_mm_pos = (int)sp;
                                    uint32_t rb_prev = (rp > 0) ? b2_ref_code(ref->seq[roff + rp - 1]) : 4;
                                    uint32_t rb_next = (rp + 1 < (int64_t)rlen) ? b2_ref_code(ref->seq[roff + rp + 1]) : 4;
                                    int refk3 = (rb_prev < 4 && rb_next < 4) ? (int)((rb_prev * 4 + rcode) * 4 + rb_next) : 64;
                                    uint64_t base = ((uint64_t)(rcode * 8) * 64 + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                                    benc_tree(&se, mm_counts, base, 3, bcode, recip, COUNT_LIMIT);
                                    if (bcode == 4) benc_raw_bits(&se, nib, 4);
                                    prev2 = prev1; prev1 = bcode;
                                }
                            } else {
                                int refbase = (valid_ref && (uint64_t)rp < rlen) ? (int)b2_ref_code(ref->seq[roff + rp]) : 4;
                                int refk3 = 0;
                                if (valid_ref && (uint64_t)rp < rlen) {
                                    uint32_t rb_prev = (rp > 0) ? b2_ref_code(ref->seq[roff + rp - 1]) : 4;
                                    uint32_t rb_next = (rp + 1 < (int64_t)rlen) ? b2_ref_code(ref->seq[roff + rp + 1]) : 4;
                                    refk3 = (rb_prev < 4 && refbase < 4 && rb_next < 4) ? (int)((rb_prev * 4 + refbase) * 4 + rb_next) : 64;
                                }
                                uint32_t lctx = prev2 * 5 + prev1;
                                uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                                benc_tree(&se, lit_counts, base, 3, bcode, recip, COUNT_LIMIT);
                                if (bcode == 4) benc_raw_bits(&se, nib, 4);
                                prev2 = prev1; prev1 = bcode; prev_mm = 0;
                            }
                            rp++; sp++;
                        }
                    } else if (op == 1) {
                        for (uint32_t k = 0; k < len; k++) {
                            if (sp >= L) SEQ_FAIL_CLEAN;
                            uint8_t nib = (sp & 1) ? (raw[r->seq_off + (sp >> 1)] & 15) : (raw[r->seq_off + (sp >> 1)] >> 4);
                            uint32_t bcode = b2_nib_code(nib);
                            int refbase = (valid_ref && (uint64_t)rp < rlen) ? (int)b2_ref_code(ref->seq[roff + rp]) : 4;
                            int refk3 = 0;
                            if (valid_ref && (uint64_t)rp < rlen) {
                                uint32_t rb_prev = (rp > 0) ? b2_ref_code(ref->seq[roff + rp - 1]) : 4;
                                uint32_t rb_next = (rp + 1 < (int64_t)rlen) ? b2_ref_code(ref->seq[roff + rp + 1]) : 4;
                                refk3 = (rb_prev < 4 && refbase < 4 && rb_next < 4) ? (int)((rb_prev * 4 + refbase) * 4 + rb_next) : 64;
                            }
                            uint32_t lctx = prev2 * 5 + prev1;
                            uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                            benc_tree(&se, lit_counts, base, 3, bcode, recip, COUNT_LIMIT);
                            if (bcode == 4) benc_raw_bits(&se, nib, 4);
                            prev2 = prev1; prev1 = bcode; sp++;
                        }
                        prev_indel = 1;
                    } else if (op == 4) {
                        uint32_t run_off = (uint32_t)clip_raw.len;
                        for (uint32_t k = 0; k < len; k++) {
                            if (sp >= L) SEQ_FAIL_CLEAN;
                            uint8_t nib = (sp & 1) ? (raw[r->seq_off + (sp >> 1)] & 15) : (raw[r->seq_off + (sp >> 1)] >> 4);
                            buf_put(&clip_raw, nib);
                            sp++;
                        }
                        uint32_t run_len = (uint32_t)clip_raw.len - run_off;
                        if (run_len > 0) {
                            if (n_clip_runs >= cap_clip_runs) {
                                cap_clip_runs = cap_clip_runs ? cap_clip_runs * 2 : 256;
                                clip_runs = (ClipRun*)realloc(clip_runs, sizeof(ClipRun) * (size_t)cap_clip_runs);
                                if (!clip_runs) { cap_clip_runs = 0; SEQ_FAIL_CLEAN; }
                            }
                            clip_runs[n_clip_runs].off = run_off; clip_runs[n_clip_runs].len = run_len; n_clip_runs++;
                        }
                    } else if (op == 2 || op == 3) { rp += len; prev_indel = 1; }
                }
                while (sp < L) {
                    uint8_t nib = (sp & 1) ? (raw[r->seq_off + (sp >> 1)] & 15) : (raw[r->seq_off + (sp >> 1)] >> 4);
                    uint32_t bcode = b2_nib_code(nib);
                    int refbase = (valid_ref && (uint64_t)rp < rlen) ? (int)b2_ref_code(ref->seq[roff + rp]) : 4;
                    int refk3 = 0;
                    if (valid_ref && (uint64_t)rp < rlen) {
                        uint32_t rb_prev = (rp > 0) ? b2_ref_code(ref->seq[roff + rp - 1]) : 4;
                        uint32_t rb_next = (rp + 1 < (int64_t)rlen) ? b2_ref_code(ref->seq[roff + rp + 1]) : 4;
                        refk3 = (rb_prev < 4 && refbase < 4 && rb_next < 4) ? (int)((rb_prev * 4 + refbase) * 4 + rb_next) : 64;
                    }
                    uint32_t lctx = prev2 * 5 + prev1;
                    uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                    benc_tree(&se, lit_counts, base, 3, bcode, recip, COUNT_LIMIT);
                    if (bcode == 4) benc_raw_bits(&se, nib, 4);
                    prev2 = prev1; prev1 = bcode; sp++;
                }
                if (L & 1) {
                    uint8_t last = raw[r->seq_off + (L - 1) / 2]; uint8_t pad = last & 15;
                    if (pad != 0) { pad_idx[n_pad] = (uint32_t)i; pad_val[n_pad] = pad; n_pad++; }
                }
            }
            #undef SEQ_FAIL_CLEAN
            benc_finish(&se);
            {
                size_t range_len = seq_sec.len;
                Buf packed; buf_init(&packed, (clip_raw.len + 1) / 2 + 16);
                for (size_t ci = 0; ci + 1 < clip_raw.len; ci += 2) buf_put(&packed, (uint8_t)((clip_raw.p[ci] << 4) | clip_raw.p[ci + 1]));
                if (clip_raw.len & 1) buf_put(&packed, (uint8_t)(clip_raw.p[clip_raw.len - 1] << 4));
                Buf clip_comp; buf_init(&clip_comp, 1024);
                uint8_t clip_method = 0;
                if (packed.len > 0 && zstd_comp(packed.p, packed.len, &clip_comp, ZSTD_LEVEL) == 0 && clip_comp.len < packed.len) clip_method = 1;
                else { clip_comp.len = 0; buf_putn(&clip_comp, packed.p, packed.len); }
                if (use_ref && ref && ref->clip_index && clip_raw.len > 0) {
                    Buf m2; memset(&m2, 0, sizeof(m2));
                    int mr = clip_encode_method2(&m2, clip_raw.p, (uint32_t)clip_raw.len, clip_runs, n_clip_runs, ref, (const ClipIndex*)ref->clip_index);
                    if (mr == 0 && m2.len < clip_comp.len) {
                        buf_free(&clip_comp); clip_comp = m2; clip_method = 2;
                    } else buf_free(&m2);
                }
                Buf seq2; buf_init(&seq2, range_len + 13 + clip_comp.len);
                buf_put_u32(&seq2, (uint32_t)range_len);
                buf_putn(&seq2, seq_sec.p, range_len);
                buf_put_u32(&seq2, (uint32_t)packed.len);
                buf_put_u32(&seq2, (uint32_t)clip_comp.len);
                buf_put(&seq2, clip_method);
                buf_putn(&seq2, clip_comp.p, clip_comp.len);
                buf_free(&seq_sec); seq_sec = seq2;
                buf_free(&packed); buf_free(&clip_comp); buf_free(&clip_raw); free(clip_runs);
            }
            free(match_counts); free(mm_counts); free(lit_counts);
        } else {
            Buf seq_raw; buf_init(&seq_raw, total_seq_bytes + 16);
            for (int i = 0; i < n_recs; i++) {
                const Rec *r = &recs[i]; uint64_t nb = ((uint64_t)r->l_seq + 1) / 2;
                if (nb) { if (is_dedup[i]) { for (uint64_t k = 0; k < nb; k++) buf_put(&seq_raw, 0); } else buf_putn(&seq_raw, raw + r->seq_off, nb); }
            }
            if (zstd_comp(seq_raw.p, seq_raw.len, &seq_sec, ZSTD_LEVEL) != 0) { seq_sec.len = 0; buf_putn(&seq_sec, seq_raw.p, seq_raw.len); seq_method = METHOD_RAW; }
            buf_free(&seq_raw);
        }
    }
    // ---- QUAL ----
    Buf qual_freq, qual_bin, qual_esc, qual_stats;
    buf_init(&qual_freq, 1 << 16); buf_init(&qual_bin, 1024); buf_init(&qual_esc, 64); buf_init(&qual_stats, 1024);
    int has_esc = 0;
    if (qual_encode(m, raw, recs, n_recs, cigs, ref, raw, raw_len, skip_qual, &qual_freq, &qual_bin, &qual_esc, &qual_stats, &has_esc) != 0) return -1;
    Buf qual_sec; buf_init(&qual_sec, qual_freq.len + qual_bin.len + 16);
    buf_put(&qual_sec, has_esc ? 1 : 0);
    buf_put_u32(&qual_sec, (uint32_t)qual_bin.len); buf_put_u32(&qual_sec, (uint32_t)qual_freq.len);
    buf_putn(&qual_sec, qual_bin.p, qual_bin.len); buf_putn(&qual_sec, qual_freq.p, qual_freq.len);
    // ---- AUX ----
    Buf aux_mm, aux_md, aux_ml, aux_rest, aux_struct;
    buf_init(&aux_mm, 4096); buf_init(&aux_md, 1024); buf_init(&aux_ml, 4096); buf_init(&aux_rest, 4096); buf_init(&aux_struct, 4096);
    MmEncCtx local_mmc; int *local_prim = NULL;
    const MmEncCtx *mmc = g_mm_enc;
    if (!mmc) {
        local_prim = (int*)malloc(4 * (size_t)(n_recs + 1));
        if (!local_prim || build_mm_rec_prim(raw, recs, n_recs, local_prim) != 0) { free(local_prim); return -1; }
        local_mmc.raw = raw; local_mmc.recs = recs; local_mmc.n_recs = n_recs; local_mmc.rec_prim = local_prim;
        mmc = &local_mmc;
    }
    int aux_rc = aux_encode_block(raw, recs, n_recs, cigs, ref, raw, raw_len, md_force, rec_base, is_dedup, mmc, &aux_mm, &aux_md, &aux_ml, &aux_rest, &aux_struct);
    free(local_prim);
    if (aux_rc != 0) return -1;
    // ---- MISC ----
    Buf misc; buf_init(&misc, 1024);
    {
        // bin exceptions
        uint32_t *bin_idx = (uint32_t*)malloc(4 * (n_recs + 1)); uint16_t *bin_val = (uint16_t*)malloc(2 * (n_recs + 1)); int n_bin = 0;
        for (int i = 0; i < n_recs; i++) {
            const Rec *r = &recs[i];
            uint64_t rlen = b2_ref_span(cigs + r->cig_off, r->n_cig);
            uint16_t calc = b2_reg2bin(r->pos, (int64_t)r->pos + (int64_t)rlen);
            if (calc != r->bin) { bin_idx[n_bin] = (uint32_t)i; bin_val[n_bin] = r->bin; n_bin++; }
        }
        buf_put_varint(&misc, (uint64_t)n_bin);
        for (int j = 0; j < n_bin; j++) { buf_put_varint(&misc, bin_idx[j]); buf_put_u16(&misc, bin_val[j]); }
        buf_put_varint(&misc, (uint64_t)qual_esc.len); buf_putn(&misc, qual_esc.p, qual_esc.len);
        buf_put_varint(&misc, (uint64_t)n_pad);
        for (int j = 0; j < n_pad; j++) { buf_put_varint(&misc, pad_idx[j]); buf_put(&misc, (uint8_t)pad_val[j]); }
        buf_put_varint(&misc, (uint64_t)qual_stats.len); buf_putn(&misc, qual_stats.p, qual_stats.len);
        buf_put_varint(&misc, (uint64_t)n_dedup);
        for (int j = 0; j < n_dedup; j++) {
            buf_put_varint(&misc, dedup[j].rec);
            buf_put_varint(&misc, dedup[j].prim);
            buf_put_varint(&misc, dedup[j].off);
            buf_put(&misc, dedup[j].flags);
        }
        free(bin_idx); free(bin_val);
    }
    // ---- header ----
    Buf hdr_comp; buf_init(&hdr_comp, 1024); uint8_t hdr_method = METHOD_RAW;
    if (has_header) {
        if (zstd_comp(raw, hdr_len, &hdr_comp, ZSTD_LEVEL) == 0 && hdr_comp.len < hdr_len) hdr_method = METHOD_ZSTD;
        else { hdr_comp.len = 0; buf_putn(&hdr_comp, raw, hdr_len); hdr_method = METHOD_RAW; }
    }
    // ---- sections ----
    Section secs[N_SECTIONS];
    sec_zstd(&secs[SEC_META], SEC_META, meta.p, meta.len);
    sec_zstd(&secs[SEC_NAMES], SEC_NAMES, names_sec.p, names_sec.len);
    sec_take(&secs[SEC_CIGAR], SEC_CIGAR, METHOD_RANGE, (uint32_t)(total_cig * 4), &cigar_sec);
    sec_take(&secs[SEC_QUAL], SEC_QUAL, METHOD_QUAL, 0, &qual_sec);
    sec_take(&secs[SEC_SEQ], SEC_SEQ, seq_method, (uint32_t)total_seq_bytes, &seq_sec);
    sec_take(&secs[SEC_AUX_MM], SEC_AUX_MM, METHOD_AUX, 0, &aux_mm);
    sec_take(&secs[SEC_AUX_MD], SEC_AUX_MD, METHOD_AUX, 0, &aux_md);
    sec_take(&secs[SEC_AUX_ML], SEC_AUX_ML, METHOD_AUX, 0, &aux_ml);
    sec_take(&secs[SEC_AUX_REST], SEC_AUX_REST, METHOD_AUX, 0, &aux_rest);
    sec_take(&secs[SEC_AUX_STRUCT], SEC_AUX_STRUCT, METHOD_AUX, 0, &aux_struct);
    sec_zstd(&secs[SEC_MISC], SEC_MISC, misc.p, misc.len);
    // ---- assemble payload ----
    pay->len = 0;
    buf_putn(pay, "BAMZ", 4); buf_put(pay, BAMZ2_VERSION);
    uint8_t pflags = (has_header ? 1 : 0) | (use_ref ? 2 : 0) | (has_esc ? 4 : 0);
    buf_put(pay, pflags); buf_put_u16(pay, 0);
    buf_put_u32(pay, (uint32_t)n_recs); buf_put_u32(pay, (uint32_t)raw_len);
    buf_put_u16(pay, N_SECTIONS); buf_put_u16(pay, 0);
    if (has_header) { buf_put_u32(pay, (uint32_t)hdr_len); buf_put_u32(pay, (uint32_t)hdr_comp.len); buf_put(pay, hdr_method); buf_putn(pay, hdr_comp.p, hdr_comp.len); }
    if (use_ref) {
        buf_put_u64(pay, ref->hash); buf_put_u32(pay, ref->n_map);
        for (uint32_t i = 0; i < ref->n_map; i++) buf_put_u16(pay, ref->ref_map[i]);
    }
    for (int i = 0; i < N_SECTIONS; i++) {
        buf_put(pay, secs[i].id); buf_put(pay, secs[i].method); buf_put_u32(pay, secs[i].raw_len); buf_put_u32(pay, secs[i].comp_len); buf_put_u16(pay, 0);
    }
    for (int i = 0; i < N_SECTIONS; i++) { buf_putn(pay, secs[i].data.p, secs[i].data.len); g_sec_comp[i] = secs[i].comp_len; g_sec_raw[i] = secs[i].raw_len; g_sec_total[i] += secs[i].comp_len; }
    // cleanup
    for (int i = 0; i < N_SECTIONS; i++) buf_free(&secs[i].data);
    buf_free(&meta); buf_free(&names_sec); buf_free(&hdr_comp); buf_free(&misc);
    buf_free(&qual_freq); buf_free(&qual_bin); buf_free(&qual_esc); buf_free(&qual_stats);
    free(pad_idx); free(pad_val); free(recs); free(cigs); free(recip);
    free(dedup); free(is_dedup); free(skip_qual); free(md_force);
    return 0;
}

#define AUX_GLOBAL_METHOD 5
static const int g_aux_secs[5] = { SEC_AUX_MM, SEC_AUX_MD, SEC_AUX_ML, SEC_AUX_REST, SEC_AUX_STRUCT };

typedef struct {
    uint32_t nblocks;
    uint8_t *aux_blob[5]; size_t aux_total[5];
    const uint8_t **aux_ptr[5]; uint32_t *aux_len[5];
    DedupEnt *dedup_plan; int n_dedup;
} BamzGlobal;

static void free_global(BamzGlobal *g) {
    for (int k = 0; k < 5; k++) { free(g->aux_blob[k]); free(g->aux_ptr[k]); free(g->aux_len[k]); }
    free(g->dedup_plan);
    memset(g, 0, sizeof(*g));
}

// ---------- decode block ----------
static int bamz2_decode_block_global_payload(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base);
typedef struct {
    const Model *m;
    const uint8_t *comp; size_t comp_len;
    const RefData *ref;
    Buf *out;
    int rec_base;
    Buf full;
    uint8_t pflags;
    int has_header, has_ref, has_esc;
    const uint8_t *hdr_src; size_t hdr_clen, hdr_raw_len; uint8_t hdr_method;
    uint16_t *ref_map; uint32_t n_map; uint64_t ref_hash;
    RefData rview;
    const RefData *rp;
    uint8_t sec_method[N_SECTIONS]; uint32_t sec_raw[N_SECTIONS], sec_comp[N_SECTIONS]; size_t sec_off[N_SECTIONS]; const uint8_t *sec_ptr[N_SECTIONS];
    Buf misc, meta, names_sec, seq_buf, qual_buf, aux_out;
    Rec *recs; uint32_t *cigs;
    uint32_t *aux_off_arr, *aux_len_arr;
    uint8_t *names_blob; uint32_t *name_off; uint16_t *name_len;
    uint8_t *seq_nib; uint8_t *qual; uint8_t *clip_buf; size_t clip_len;
    uint32_t *bin_idx; uint16_t *bin_val; int n_bin;
    uint32_t *pad_idx; uint8_t *pad_val; int n_pad;
    const uint8_t *qual_esc; size_t n_esc;
    const uint8_t *qual_stats; size_t n_qstats;
    uint32_t *dedup_rec, *dedup_prim, *dedup_off; uint8_t *dedup_flags; int n_dedup;
    uint8_t *is_dedup, *skip_qual;
    uint64_t n_recs, raw_len, total_seq, total_seq_bytes;
    int ver;
    uint32_t *recip;
    QualJob qjob;
    MmDeferTok *dtoks; int n_dtoks;
    MmDeferCtx *defer_ctx; int defer_slot;
    const DedupEnt *gdedup; int n_gdedup; int skip_qual_all;
} BlockDec;

static void block_dec_free(BlockDec *bd) {
    free(bd->dtoks);
    free(bd->recip); free(bd->ref_map); free(bd->recs); free(bd->cigs);
    free(bd->aux_off_arr); free(bd->aux_len_arr); free(bd->clip_buf);
    free(bd->dedup_rec); free(bd->dedup_prim); free(bd->dedup_off); free(bd->dedup_flags);
    free(bd->is_dedup); free(bd->skip_qual);
    free(bd->names_blob); free(bd->name_off); free(bd->name_len); free(bd->seq_nib); free(bd->qual);
    free(bd->bin_idx); free(bd->bin_val); free(bd->pad_idx); free(bd->pad_val);
    buf_free(&bd->misc); buf_free(&bd->meta); buf_free(&bd->names_sec); buf_free(&bd->seq_buf); buf_free(&bd->qual_buf); buf_free(&bd->aux_out);
    buf_free(&bd->full);
    qual_job_free(&bd->qjob);
    memset(bd, 0, sizeof(*bd));
}

static int bamz2_decode_block_prepare(BlockDec *bd, const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base, const BamzGlobal *g, int bi, MmDeferCtx *dctx, int dslot, const DedupEnt *gdedup, int n_gdedup, int skip_qual_all) {
    bd->m = m; bd->comp = comp; bd->comp_len = comp_len; bd->ref = ref; bd->out = out; bd->rec_base = rec_base;
    bd->defer_ctx = dctx; bd->defer_slot = dslot;
    bd->gdedup = gdedup; bd->n_gdedup = n_gdedup; bd->skip_qual_all = skip_qual_all;
    uint32_t *recip = b2_recip_table(COUNT_LIMIT);
    bd->recip = recip;
    if (!recip) return -1;
    if (comp_len < 20 || memcmp(comp, "BAMZ", 4) != 0 || comp[4] < BAMZ2_VER_V4 || comp[4] > BAMZ2_VERSION) return -1;
    bd->ver = comp[4];
    uint8_t pflags = comp[5];
    if (pflags & ~15) return -1;
    if (!(pflags & 8) && rd_u16(comp, 6) != 0) return -1;
    uint64_t n_recs = rd_u32(comp, 8), raw_len = rd_u32(comp, 12);
    if (n_recs > raw_len / 32) return -1;
    if (rd_u16(comp, 16) != N_SECTIONS || rd_u16(comp, 18) != 0) return -1;
    int has_header = (pflags & 1) != 0, has_ref = (pflags & 2) != 0, has_esc = (pflags & 4) != 0;
    bd->pflags = pflags; bd->has_header = has_header; bd->has_ref = has_ref; bd->has_esc = has_esc;
    bd->n_recs = n_recs; bd->raw_len = raw_len;
    size_t pos = 20;
    const uint8_t *hdr_src = NULL; size_t hdr_clen = 0, hdr_raw_len = 0; uint8_t hdr_method = 0;
    if (has_header) {
        if (pos + 9 > comp_len) return -1;
        hdr_raw_len = rd_u32(comp, pos); hdr_clen = rd_u32(comp, pos + 4); hdr_method = comp[pos + 8]; pos += 9;
        if (pos + hdr_clen > comp_len) return -1;
        hdr_src = comp + pos; pos += hdr_clen;
    }
    bd->hdr_src = hdr_src; bd->hdr_clen = hdr_clen; bd->hdr_raw_len = hdr_raw_len; bd->hdr_method = hdr_method;
    uint16_t *ref_map = NULL; uint32_t n_map = 0; uint64_t ref_hash = 0;
    if (has_ref) {
        if (pos + 12 > comp_len) return -1;
        ref_hash = rd_u64(comp, pos); n_map = rd_u32(comp, pos + 8); pos += 12;
        if (n_map > 1000000 || pos + (uint64_t)n_map * 2 > comp_len) return -1;
        ref_map = (uint16_t*)malloc(2 * (n_map + 1));
        if (!ref_map) return -1;
        bd->ref_map = ref_map;
        for (uint32_t i = 0; i < n_map; i++) { ref_map[i] = (uint16_t)rd_u16(comp, pos + i * 2); if (ref_map[i] != 0xFFFF && (!ref || ref_map[i] >= ref->n_ref)) return -1; }
        pos += (uint64_t)n_map * 2;
        if (!ref || ref->hash == 0 || ref->hash != ref_hash) return -1;
    }
    bd->n_map = n_map; bd->ref_hash = ref_hash;
    if (pflags & 8) {
        if (pos + 4 > comp_len) return -1;
        uint32_t gl = rd_u32(comp, pos); pos += 4;
        if (pos + gl > comp_len) return -1;
        pos += gl;
    }
    if (pos + N_SECTIONS * 12 > comp_len) return -1;
    uint8_t *sec_method = bd->sec_method; uint32_t *sec_raw = bd->sec_raw, *sec_comp = bd->sec_comp; size_t *sec_off = bd->sec_off;
    for (int j = 0; j < N_SECTIONS; j++) {
        if (comp[pos] != j || rd_u16(comp, pos + 10) != 0) return -1;
        sec_method[j] = comp[pos + 1]; sec_raw[j] = rd_u32(comp, pos + 2); sec_comp[j] = rd_u32(comp, pos + 6); pos += 12;
    }
    for (int j = 0; j < N_SECTIONS; j++) { if (pos + sec_comp[j] > comp_len) return -1; sec_off[j] = pos; pos += sec_comp[j]; }
    if (pos != comp_len) return -1;
    for (int j = 0; j < N_SECTIONS; j++) bd->sec_ptr[j] = comp + sec_off[j];
    if (g) {
        for (int k = 0; k < 5; k++) {
            int j = g_aux_secs[k];
            if (sec_method[j] == AUX_GLOBAL_METHOD) {
                if (bi < 0 || (uint32_t)bi >= g->nblocks) return -1;
                uint32_t l = g->aux_len[k][bi];
                sec_method[j] = METHOD_AUX; sec_raw[j] = l; sec_comp[j] = l; bd->sec_ptr[j] = g->aux_ptr[k][bi];
            }
        }
    }
    RefData *rview = &bd->rview;
    memset(rview, 0, sizeof(*rview));
    if (ref) { rview->seq = ref->seq; rview->seq_len = ref->seq_len; rview->seq_off = ref->seq_off; rview->seq_len_arr = ref->seq_len_arr; rview->n_ref = ref->n_ref; }
    rview->ref_map = ref_map; rview->n_map = n_map; rview->hash = ref_hash;
    const RefData *rp = has_ref ? rview : NULL;
    bd->rp = rp;
    Buf *misc = &bd->misc, *meta = &bd->meta, *names_sec = &bd->names_sec, *seq_buf = &bd->seq_buf, *qual_buf = &bd->qual_buf, *aux_out = &bd->aux_out;
    buf_init(misc, 1024); buf_init(meta, 4096); buf_init(names_sec, 1024); buf_init(seq_buf, 4096); buf_init(qual_buf, 4096); buf_init(aux_out, 4096);
    Rec *recs = NULL; uint32_t *cigs = NULL;
    uint8_t *names_blob = NULL; uint32_t *name_off = NULL; uint16_t *name_len = NULL;
    uint8_t *seq_nib = NULL; uint8_t *qual = NULL; uint8_t *clip_buf = NULL; size_t clip_len = 0, clip_pos = 0;
    uint32_t *bin_idx = NULL; uint16_t *bin_val = NULL; int n_bin = 0;
    uint32_t *pad_idx = NULL; uint8_t *pad_val = NULL; int n_pad = 0;
    const uint8_t *qual_esc = NULL; size_t n_esc = 0;
    const uint8_t *qual_stats = NULL; size_t n_qstats = 0;
    uint32_t *dedup_rec = NULL, *dedup_prim = NULL, *dedup_off = NULL; uint8_t *dedup_flags = NULL; int n_dedup = 0;
    uint8_t *is_dedup = NULL, *skip_qual = NULL;
    uint32_t *aux_off_arr = NULL, *aux_len_arr = NULL;
    #define DECOMP(id, dst) do { \
        if (sec_method[id] == METHOD_ZSTD) { \
            unsigned long long fcs = ZSTD_getFrameContentSize(bd->sec_ptr[id], sec_comp[id]); \
            if (fcs == ZSTD_CONTENTSIZE_ERROR || fcs == ZSTD_CONTENTSIZE_UNKNOWN || fcs > (1ULL<<31)) goto fail; \
            buf_reserve(&(dst), (size_t)fcs); (dst).len = (size_t)fcs; \
            if (ZSTD_decompress((dst).p, (size_t)fcs, bd->sec_ptr[id], sec_comp[id]) != (size_t)fcs) goto fail; \
        } else if (sec_method[id] == METHOD_RAW) { \
            (dst).len = 0; buf_putn(&(dst), bd->sec_ptr[id], sec_comp[id]); \
        } else goto fail; \
    } while(0)
    // MISC
    DECOMP(SEC_MISC, *misc);
    {
        Rd r = { misc->p, misc->len, 0, 0 };
        uint64_t nb = rd_varint(&r); if (nb > n_recs) goto fail; n_bin = (int)nb;
        bin_idx = (uint32_t*)malloc(4 * (n_bin + 1)); bin_val = (uint16_t*)malloc(2 * (n_bin + 1));
        bd->bin_idx = bin_idx; bd->bin_val = bin_val; bd->n_bin = n_bin;
        for (int j = 0; j < n_bin; j++) { uint64_t ri = rd_varint(&r); if (ri >= n_recs || r.pos + 2 > r.len) goto fail; bin_idx[j] = (uint32_t)ri; bin_val[j] = (uint16_t)rd_u16(r.d, r.pos); r.pos += 2; }
        uint64_t ne = rd_varint(&r); if (ne > r.len - r.pos) goto fail; n_esc = ne; qual_esc = r.d + r.pos; r.pos += ne;
        uint64_t np = rd_varint(&r); if (np > n_recs) goto fail; n_pad = (int)np;
        pad_idx = (uint32_t*)malloc(4 * (n_pad + 1)); pad_val = (uint8_t*)malloc(n_pad + 1);
        bd->pad_idx = pad_idx; bd->pad_val = pad_val; bd->n_pad = n_pad;
        for (int j = 0; j < n_pad; j++) { uint64_t ri = rd_varint(&r); if (ri >= n_recs || r.pos + 1 > r.len) goto fail; pad_idx[j] = (uint32_t)ri; pad_val[j] = r.d[r.pos++]; }
        uint64_t ns = rd_varint(&r); if (ns > r.len - r.pos) goto fail; n_qstats = ns; qual_stats = r.d + r.pos; r.pos += ns;
        uint64_t nd = rd_varint(&r); if (nd > n_recs) goto fail; n_dedup = (int)nd;
        bd->qual_esc = qual_esc; bd->n_esc = n_esc; bd->qual_stats = qual_stats; bd->n_qstats = n_qstats; bd->n_dedup = n_dedup;
        if (n_dedup) {
            dedup_rec = (uint32_t*)malloc(4 * n_dedup); dedup_prim = (uint32_t*)malloc(4 * n_dedup);
            dedup_off = (uint32_t*)malloc(4 * n_dedup); dedup_flags = (uint8_t*)malloc(n_dedup);
            bd->dedup_rec = dedup_rec; bd->dedup_prim = dedup_prim; bd->dedup_off = dedup_off; bd->dedup_flags = dedup_flags;
            if (!dedup_rec || !dedup_prim || !dedup_off || !dedup_flags) goto fail;
            for (int j = 0; j < n_dedup; j++) {
                uint64_t ri = rd_varint(&r), pi = rd_varint(&r), of = rd_varint(&r);
                if (ri >= n_recs || pi >= n_recs || r.pos >= r.len) goto fail;
                dedup_rec[j] = (uint32_t)ri; dedup_prim[j] = (uint32_t)pi; dedup_off[j] = (uint32_t)of; dedup_flags[j] = r.d[r.pos++];
                if (dedup_flags[j] & ~3) goto fail;
            }
        }
        if (r.pos != r.len) goto fail;
    }
    // META
    DECOMP(SEC_META, *meta);
    recs = (Rec*)calloc(n_recs + 1, sizeof(Rec));
    bd->recs = recs;
    if (!recs) goto fail;
    uint64_t total_seq = 0, total_seq_bytes = 0, total_cig = 0;
    {
        if (bd->ver >= 5) {
            if (meta_decode_col(meta->p, meta->len, recs, n_recs, raw_len, &total_seq, &total_seq_bytes, &total_cig) != 0) goto fail;
        } else {
        Rd r = { meta->p, meta->len, 0, 0 };
        int32_t prev_ref = 0, prev_pos = 0;
        for (uint64_t i = 0; i < n_recs; i++) {
            int64_t ref_id64 = (int64_t)prev_ref + unzigzag64(rd_varint(&r));
            if (ref_id64 < -1 || ref_id64 > 2147483647LL) goto fail;
            int32_t ref_id = (int32_t)ref_id64;
            int64_t dpos = unzigzag64(rd_varint(&r));
            int64_t pos64 = (ref_id == prev_ref) ? (int64_t)prev_pos + dpos : dpos;
            if (pos64 < -1 || pos64 > 2147483647LL) goto fail;
            if (r.pos + 1 > r.len) goto fail;
            uint8_t mapq = r.d[r.pos++];
            uint64_t flag = rd_varint(&r); if (flag > 65535) goto fail;
            uint64_t l_seq = rd_varint(&r); if (l_seq > raw_len) goto fail;
            uint64_t n_cig = rd_varint(&r); if (n_cig > 65535) goto fail;
            int64_t nref = unzigzag64(rd_varint(&r)); if (nref < -1 || nref > 2147483647LL) goto fail;
            int64_t npos = unzigzag64(rd_varint(&r)); if (npos < -1 || npos > 2147483647LL) goto fail;
            int64_t tlen = unzigzag64(rd_varint(&r)); if (tlen < -2147483648LL || tlen > 2147483647LL) goto fail;
            uint64_t ni = rd_varint(&r);
            total_seq += l_seq; if (total_seq > raw_len) goto fail;
            total_seq_bytes += (l_seq + 1) / 2; if (total_seq_bytes > raw_len) goto fail;
            total_cig += n_cig; if (total_cig > raw_len / 4 + 1) goto fail;
            Rec *rc = &recs[i];
            rc->ref_id = ref_id; rc->pos = (int32_t)pos64; rc->mapq = mapq; rc->flag = (uint16_t)flag; rc->l_seq = (uint32_t)l_seq;
            rc->n_cig = (uint16_t)n_cig; rc->nref = (int32_t)nref; rc->npos = (int32_t)npos; rc->tlen = (int32_t)tlen;
            rc->name_off = ni; // temporarily store name_idx
            prev_ref = ref_id; prev_pos = (int32_t)pos64;
        }
        if (r.pos != r.len) goto fail;
        }
        bd->total_seq = total_seq; bd->total_seq_bytes = total_seq_bytes;
        is_dedup = (uint8_t*)calloc(n_recs + 1, 1); skip_qual = (uint8_t*)calloc(n_recs + 1, 1);
        bd->is_dedup = is_dedup; bd->skip_qual = skip_qual;
        if (!is_dedup || !skip_qual) goto fail;
        for (int j = 0; j < n_dedup; j++) {
            if (dedup_rec[j] == dedup_prim[j]) goto fail;
            is_dedup[dedup_rec[j]] = 1;
        }
        for (int j = 0; j < n_dedup; j++) {
            uint32_t ri = dedup_rec[j], pi = dedup_prim[j];
            if (is_dedup[pi]) goto fail;
            if (recs[ri].l_seq == 0 || (uint64_t)dedup_off[j] + recs[ri].l_seq > recs[pi].l_seq) goto fail;
            if (dedup_flags[j] & 2) skip_qual[ri] = 1;
        }
        if (gdedup) {
            for (int j = 0; j < n_gdedup; j++) {
                uint32_t gr = gdedup[j].rec;
                if (gr >= (uint32_t)rec_base && gr < (uint32_t)(rec_base + n_recs)) {
                    int li = (int)(gr - (uint32_t)rec_base);
                    is_dedup[li] = 1;
                    if (gdedup[j].flags & 2) skip_qual[li] = 1;
                }
            }
        }
        // NAMES
        DECOMP(SEC_NAMES, *names_sec);
        uint64_t n_names = 0;
        if (bd->ver >= 5) {
            Buf nb;
            if (names_decode_v5(names_sec->p, names_sec->len, n_recs, raw_len, &nb, &name_off, &name_len) != 0) goto fail;
            bd->name_off = name_off; bd->name_len = name_len;
            names_blob = nb.p; bd->names_blob = names_blob;
            { Rd h = { names_sec->p, names_sec->len, 0, 0 }; n_names = rd_varint(&h); }
        } else {
        Rd nr = { names_sec->p, names_sec->len, 0, 0 };
        n_names = rd_varint(&nr); if (n_names > n_recs) goto fail;
        Buf nb; buf_init(&nb, (size_t)n_names * 40);
        if (!nb.p) goto fail;
        name_off = (uint32_t*)malloc(4 * (n_names + 1)); name_len = (uint16_t*)malloc(2 * (n_names + 1));
        bd->name_off = name_off; bd->name_len = name_len;
        for (uint64_t j = 0; j < n_names; j++) {
            if (nr.pos >= nr.len) { buf_free(&nb); goto fail; }
            uint8_t kind = nr.d[nr.pos++];
            name_off[j] = (uint32_t)nb.len;
            if (kind == 0) {
                if (nr.pos + 16 > nr.len) { buf_free(&nb); goto fail; }
                name_len[j] = 36; push_uuid_str(&nb, nr.d + nr.pos); nr.pos += 16;
            } else if (kind == 1) {
                uint64_t ln = rd_varint(&nr); if (ln > 254 || nr.pos + ln > nr.len) { buf_free(&nb); goto fail; }
                name_len[j] = (uint16_t)ln; buf_putn(&nb, nr.d + nr.pos, ln); nr.pos += ln;
            } else { buf_free(&nb); goto fail; }
            if (nb.len > raw_len) { buf_free(&nb); goto fail; }
        }
        if (nr.pos != nr.len) { buf_free(&nb); goto fail; }
        names_blob = nb.p;
        bd->names_blob = names_blob;
        }
        for (uint64_t i = 0; i < n_recs; i++) if (recs[i].name_off >= n_names) goto fail;
        // CIGAR
        if (sec_method[SEC_CIGAR] != METHOD_RANGE) goto fail;
        cigs = (uint32_t*)malloc(4 * (total_cig + 1));
        bd->cigs = cigs;
        if (!cigs) goto fail;
        if (bd->ver >= 5) {
            if (sec_comp[SEC_CIGAR] < 1) goto fail;
            const uint8_t *csrc = bd->sec_ptr[SEC_CIGAR];
            uint8_t cflag = csrc[0];
            if (cflag & ~1) goto fail;
            int skip_flag = cflag & 1;
            BDec cd; bdec_init(&cd, csrc + 1, sec_comp[SEC_CIGAR] - 1);
            uint32_t *op_counts = (uint32_t*)calloc(4096, 4);
            uint32_t *len_counts = (uint32_t*)calloc(1536, 4);
            uint32_t *esc_counts = (uint32_t*)calloc(6 * 32, 4);
            uint32_t *mant_counts = (uint32_t*)calloc(6 * 32 * 5, 4);
            if (!op_counts || !len_counts || !esc_counts || !mant_counts) { free(op_counts); free(len_counts); free(esc_counts); free(mant_counts); goto fail; }
            uint64_t cpos = 0;
            for (uint64_t i = 0; i < n_recs; i++) {
                recs[i].cig_off = cpos;
                uint32_t prev_op = 15, prev2_op = 15;
                for (uint32_t j = 0; j < recs[i].n_cig; j++) {
                    uint32_t op = bdec_tree(&cd, op_counts, ((uint64_t)prev_op * 16 + prev2_op) * 16, 4, recip, COUNT_LIMIT);
                    if (op > 15) { free(op_counts); free(len_counts); free(esc_counts); free(mant_counts); goto fail; }
                    cigs[cpos++] = op;
                    prev2_op = prev_op; prev_op = op;
                }
            }
            cpos = 0;
            for (uint64_t i = 0; i < n_recs; i++) {
                Rec *r = &recs[i];
                int lastq = -1;
                int skip_rec = skip_flag && r->l_seq > 0;
                if (skip_rec) for (uint32_t j = 0; j < r->n_cig; j++) { uint32_t op = cigs[r->cig_off + j] & 15; if (op == 0 || op == 1 || op == 4 || op == 7 || op == 8) lastq = j; }
                uint64_t qsum = 0;
                for (uint32_t j = 0; j < r->n_cig; j++) {
                    uint32_t op = cigs[r->cig_off + j] & 15;
                    uint32_t oc = b2_op_class(op);
                    uint64_t len;
                    if (skip_rec && j == (uint32_t)lastq) {
                        if (qsum > r->l_seq) { free(op_counts); free(len_counts); free(esc_counts); free(mant_counts); goto fail; }
                        len = (uint64_t)r->l_seq - qsum;
                        if (len == 0 || len > 0x0FFFFFFFULL) { free(op_counts); free(len_counts); free(esc_counts); free(mant_counts); goto fail; }
                    } else {
                        uint32_t sym = bdec_tree(&cd, len_counts, oc * 256, 8, recip, COUNT_LIMIT);
                        if (sym == 255) {
                            uint32_t bl = bdec_tree(&cd, esc_counts, oc * 32, 5, recip, COUNT_LIMIT);
                            if (bl > 31) { free(op_counts); free(len_counts); free(esc_counts); free(mant_counts); goto fail; }
                            if (bl == 0) len = 0;
                            else {
                                int nm = (int)bl - 1 < 4 ? (int)bl - 1 : 4;
                                uint64_t v = 1ULL << (bl - 1);
                                for (int b = 0; b < nm; b++) {
                                    uint64_t idx = ((uint64_t)(oc * 32 + bl) * 5 + b);
                                    uint32_t p = model_prob(mant_counts, idx, recip);
                                    uint8_t bit = bdec_bit(&cd, p); model_update(mant_counts, idx, bit, COUNT_LIMIT);
                                    v |= (uint64_t)bit << (bl - 2 - b);
                                }
                                int rem = (int)bl - 1 - nm;
                                if (rem > 0) v |= bdec_raw_bits(&cd, rem);
                                len = v;
                            }
                        } else len = (uint64_t)sym + 1;
                    }
                    if (len > 0x0FFFFFFFULL) { free(op_counts); free(len_counts); free(esc_counts); free(mant_counts); goto fail; }
                    if (op == 0 || op == 1 || op == 4 || op == 7 || op == 8) qsum += len;
                    cigs[cpos++] = ((uint32_t)len << 4) | op;
                }
                if (skip_rec && qsum != r->l_seq) { free(op_counts); free(len_counts); free(esc_counts); free(mant_counts); goto fail; }
            }
            free(op_counts); free(len_counts); free(esc_counts); free(mant_counts);
            if (cd.over) goto fail;
        } else {
            BDec cd; bdec_init(&cd, bd->sec_ptr[SEC_CIGAR], sec_comp[SEC_CIGAR]);
            uint32_t *op_counts = (uint32_t*)calloc(256, 4);
            uint32_t *len_counts = (uint32_t*)calloc(1536, 4);
            uint32_t *esc_counts = (uint32_t*)calloc(6 * 32, 4);
            uint32_t prev_op = 15; uint64_t cpos = 0;
            for (uint64_t i = 0; i < n_recs; i++) {
                recs[i].cig_off = cpos;
                for (uint32_t j = 0; j < recs[i].n_cig; j++) {
                    uint32_t op = bdec_tree(&cd, op_counts, prev_op * 16, 4, recip, COUNT_LIMIT);
                    uint32_t oc = b2_op_class(op);
                    uint32_t sym = bdec_tree(&cd, len_counts, oc * 256, 8, recip, COUNT_LIMIT);
                    uint64_t len;
                    if (sym == 255) {
                        uint32_t bl = bdec_tree(&cd, esc_counts, oc * 32, 5, recip, COUNT_LIMIT);
                        if (bl > 31) { free(op_counts); free(len_counts); free(esc_counts); goto fail; }
                        if (bl == 0) len = 0;
                        else { uint64_t mant = bl > 1 ? bdec_raw_bits(&cd, (int)(bl - 1)) : 0; len = (1ULL << (bl - 1)) | mant; }
                    } else len = (uint64_t)sym + 1;
                    if (len > 0x0FFFFFFFULL) { free(op_counts); free(len_counts); free(esc_counts); goto fail; }
                    cigs[cpos++] = ((uint32_t)len << 4) | op;
                    prev_op = op;
                }
            }
            free(op_counts); free(len_counts); free(esc_counts);
            if (cd.over) goto fail;
        }
        // SEQ
        seq_nib = (uint8_t*)calloc(total_seq_bytes + 1, 1);
        bd->seq_nib = seq_nib;
        if (!seq_nib) goto fail;
        uint64_t seq_pos = 0;
        if (has_ref) {
            if (sec_method[SEC_SEQ] != METHOD_RANGE) goto fail;
            BDec sd;
            {
                const uint8_t *ss = bd->sec_ptr[SEC_SEQ]; size_t sl = sec_comp[SEC_SEQ];
                if (sl < 4) goto fail;
                uint32_t range_len = rd_u32(ss, 0);
                if (4 + (uint64_t)range_len + 9 > sl) goto fail;
                bdec_init(&sd, ss + 4, range_len);
                uint32_t packed_len = rd_u32(ss, 4 + range_len);
                uint32_t clip_clen = rd_u32(ss, 4 + range_len + 4);
                uint8_t clip_method = ss[4 + range_len + 8];
                if (4 + (uint64_t)range_len + 9 + clip_clen != sl) goto fail;
                if (packed_len > 0) {
                    if (clip_method == 1) {
                        clip_buf = (uint8_t*)malloc(packed_len);
                        bd->clip_buf = clip_buf; bd->clip_len = packed_len;
                        if (!clip_buf) goto fail;
                        if (ZSTD_decompress(clip_buf, packed_len, ss + 4 + range_len + 9, clip_clen) != packed_len) goto fail;
                        clip_len = packed_len;
                    } else if (clip_method == 0) {
                        if (clip_clen != packed_len) goto fail;
                        clip_buf = (uint8_t*)malloc(packed_len);
                        bd->clip_buf = clip_buf; bd->clip_len = packed_len;
                        if (!clip_buf) goto fail;
                        memcpy(clip_buf, ss + 4 + range_len + 9, packed_len);
                        clip_len = packed_len;
                    } else if (clip_method == 2) {
                        if (!has_ref || !rp) goto fail;
                        if (clip_decode_method2(ss + 4 + range_len + 9, clip_clen, rp, packed_len, &clip_buf, &clip_len) != 0) goto fail;
                        bd->clip_buf = clip_buf; bd->clip_len = clip_len;
                    } else goto fail;
                }
            }
            if (bd->ver >= 5) {
                uint32_t *match_counts = (uint32_t*)calloc(2048, 4);
                uint32_t *mm_counts = (uint32_t*)calloc(5 * 8 * 64 * 8, 4);
                uint32_t *lit_counts = (uint32_t*)calloc(25 * 8 * 64 * 8, 4);
                if (!match_counts || !mm_counts || !lit_counts) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                #define SEQ_DFAIL do { free(match_counts); free(mm_counts); free(lit_counts); goto fail; } while(0)
                for (uint64_t i = 0; i < n_recs; i++) {
                    Rec *r = &recs[i]; uint32_t L = r->l_seq; r->seq_off = seq_pos; uint64_t nb = ((uint64_t)L + 1) / 2;
                    if (L == 0) continue;
                    if (is_dedup[i]) { seq_pos += nb; continue; }
                    uint16_t contig = (rp && r->ref_id >= 0 && (uint32_t)r->ref_id < rp->n_map) ? rp->ref_map[r->ref_id] : 0xFFFF;
                    int valid_ref = (contig != 0xFFFF && r->pos >= 0);
                    uint64_t roff = valid_ref ? rp->seq_off[contig] : 0, rlen = valid_ref ? rp->seq_len_arr[contig] : 0;
                    int64_t rpos = valid_ref ? r->pos : 0; uint32_t sp = 0, prev1 = 0, prev2 = 0, prev_mm = 0, prev2_mm = 0, prev_indel = 0;
                    uint32_t mm_hist = 0; int last_mm_pos = -1000000;
                    #define SET_NIB(pos, sp2, nib) do { uint64_t bi = (pos) + ((sp2) >> 1); if (((sp2) & 1) == 0) seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0x0F) | (((nib) & 15) << 4)); else seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0xF0) | ((nib) & 15)); } while(0)
                    for (int j = 0; j < r->n_cig; j++) {
                        uint32_t c = cigs[r->cig_off + j]; uint32_t op = c & 15, len = c >> 4;
                        if (op == 0 || op == 7 || op == 8) {
                            for (uint32_t k = 0; k < len; k++) {
                                if (sp >= L) SEQ_DFAIL;
                                int use_r = valid_ref && (uint64_t)rpos < rlen;
                                uint32_t rcode = use_r ? b2_ref_code(rp->seq[roff + rpos]) : 4;
                                uint8_t nib;
                                if (use_r && rcode != 4) {
                                    int mm8 = __builtin_popcount(mm_hist & 255); if (mm8 > 7) mm8 = 7;
                                    int dist = (int)sp - last_mm_pos; int dist_b = dist <= 0 ? 0 : (dist == 1 ? 1 : (dist <= 3 ? 2 : (dist <= 7 ? 3 : (dist <= 15 ? 4 : (dist <= 31 ? 5 : (dist <= 63 ? 6 : 7))))));
                                    uint32_t base_ctx = ((prev_mm * 2 + prev2_mm) * 2 + prev_indel) * 4 + rcode;
                                    uint32_t ctx = (base_ctx * 8 + mm8) * 8 + dist_b;
                                    uint32_t p = model_prob(match_counts, ctx, recip);
                                    uint8_t is_mm = bdec_bit(&sd, p); model_update(match_counts, ctx, is_mm, COUNT_LIMIT);
                                    prev2_mm = prev_mm; prev_indel = 0;
                                    mm_hist = (mm_hist << 1) | (uint32_t)is_mm;
                                    if (is_mm == 0) { nib = b2_code_nib((uint8_t)rcode); prev_mm = 0; prev2 = prev1; prev1 = rcode; }
                                    else {
                                        prev_mm = 1; last_mm_pos = (int)sp;
                                        uint32_t rb_prev = (rpos > 0) ? b2_ref_code(rp->seq[roff + rpos - 1]) : 4;
                                        uint32_t rb_next = (rpos + 1 < (int64_t)rlen) ? b2_ref_code(rp->seq[roff + rpos + 1]) : 4;
                                        int refk3 = (rb_prev < 4 && rb_next < 4) ? (int)((rb_prev * 4 + rcode) * 4 + rb_next) : 64;
                                        uint64_t base = ((uint64_t)(rcode * 8) * 64 + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                                        uint32_t bcode = bdec_tree(&sd, mm_counts, base, 3, recip, COUNT_LIMIT);
                                        if (bcode > 4) SEQ_DFAIL;
                                        nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                                        prev2 = prev1; prev1 = bcode;
                                    }
                                } else {
                                    int refbase = (valid_ref && (uint64_t)rpos < rlen) ? (int)b2_ref_code(rp->seq[roff + rpos]) : 4;
                                    int refk3 = 0;
                                    if (valid_ref && (uint64_t)rpos < rlen) {
                                        uint32_t rb_prev = (rpos > 0) ? b2_ref_code(rp->seq[roff + rpos - 1]) : 4;
                                        uint32_t rb_next = (rpos + 1 < (int64_t)rlen) ? b2_ref_code(rp->seq[roff + rpos + 1]) : 4;
                                        refk3 = (rb_prev < 4 && refbase < 4 && rb_next < 4) ? (int)((rb_prev * 4 + refbase) * 4 + rb_next) : 64;
                                    }
                                    uint32_t lctx = prev2 * 5 + prev1;
                                    uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                                    uint32_t bcode = bdec_tree(&sd, lit_counts, base, 3, recip, COUNT_LIMIT);
                                    if (bcode > 4) SEQ_DFAIL;
                                    nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                                    prev2 = prev1; prev1 = bcode; prev_mm = 0;
                                }
                                SET_NIB(seq_pos, sp, nib); rpos++; sp++;
                            }
                        } else if (op == 1) {
                            for (uint32_t k = 0; k < len; k++) {
                                if (sp >= L) SEQ_DFAIL;
                                int refbase = (valid_ref && (uint64_t)rpos < rlen) ? (int)b2_ref_code(rp->seq[roff + rpos]) : 4;
                                int refk3 = 0;
                                if (valid_ref && (uint64_t)rpos < rlen) {
                                    uint32_t rb_prev = (rpos > 0) ? b2_ref_code(rp->seq[roff + rpos - 1]) : 4;
                                    uint32_t rb_next = (rpos + 1 < (int64_t)rlen) ? b2_ref_code(rp->seq[roff + rpos + 1]) : 4;
                                    refk3 = (rb_prev < 4 && refbase < 4 && rb_next < 4) ? (int)((rb_prev * 4 + refbase) * 4 + rb_next) : 64;
                                }
                                uint32_t lctx = prev2 * 5 + prev1;
                                uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                                uint32_t bcode = bdec_tree(&sd, lit_counts, base, 3, recip, COUNT_LIMIT);
                                if (bcode > 4) SEQ_DFAIL;
                                uint8_t nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                                SET_NIB(seq_pos, sp, nib); prev2 = prev1; prev1 = bcode; sp++;
                            }
                            prev_indel = 1;
                        } else if (op == 4) {
                            for (uint32_t k = 0; k < len; k++) {
                                if (sp >= L) SEQ_DFAIL;
                                if ((clip_pos >> 1) >= clip_len) SEQ_DFAIL;
                                uint8_t byte = clip_buf[clip_pos >> 1];
                                uint8_t nib = (clip_pos & 1) ? (byte & 15) : (byte >> 4);
                                clip_pos++;
                                SET_NIB(seq_pos, sp, nib); sp++;
                            }
                        } else if (op == 2 || op == 3) { rpos += len; prev_indel = 1; }
                    }
                    while (sp < L) {
                        int refbase = (valid_ref && (uint64_t)rpos < rlen) ? (int)b2_ref_code(rp->seq[roff + rpos]) : 4;
                        int refk3 = 0;
                        if (valid_ref && (uint64_t)rpos < rlen) {
                            uint32_t rb_prev = (rpos > 0) ? b2_ref_code(rp->seq[roff + rpos - 1]) : 4;
                            uint32_t rb_next = (rpos + 1 < (int64_t)rlen) ? b2_ref_code(rp->seq[roff + rpos + 1]) : 4;
                            refk3 = (rb_prev < 4 && refbase < 4 && rb_next < 4) ? (int)((rb_prev * 4 + refbase) * 4 + rb_next) : 64;
                        }
                        uint32_t lctx = prev2 * 5 + prev1;
                        uint64_t base = (((uint64_t)(lctx * 8) * 64) + (uint64_t)(refk3 < 64 ? refk3 : 0)) * 8;
                        uint32_t bcode = bdec_tree(&sd, lit_counts, base, 3, recip, COUNT_LIMIT);
                        if (bcode > 4) SEQ_DFAIL;
                        uint8_t nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                        SET_NIB(seq_pos, sp, nib); prev2 = prev1; prev1 = bcode; sp++;
                    }
                    #undef SET_NIB
                    seq_pos += nb;
                }
                #undef SEQ_DFAIL
                if ((clip_pos + 1) / 2 != clip_len) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                free(match_counts); free(mm_counts); free(lit_counts);
                if (sd.over) goto fail;
            } else {
            uint32_t *match_counts = (uint32_t*)calloc(128, 4);
            uint32_t *mm_counts = (uint32_t*)calloc(5 * 8, 4);
            uint32_t *lit_counts = (uint32_t*)calloc(50 * 8, 4);
            for (uint64_t i = 0; i < n_recs; i++) {
                Rec *r = &recs[i]; uint32_t L = r->l_seq; r->seq_off = seq_pos; uint64_t nb = ((uint64_t)L + 1) / 2;
                if (L == 0) continue;
                if (is_dedup[i]) { seq_pos += nb; continue; }
                uint16_t contig = (rp && r->ref_id >= 0 && (uint32_t)r->ref_id < rp->n_map) ? rp->ref_map[r->ref_id] : 0xFFFF;
                int valid_ref = (contig != 0xFFFF && r->pos >= 0);
                uint64_t roff = valid_ref ? rp->seq_off[contig] : 0, rlen = valid_ref ? rp->seq_len_arr[contig] : 0;
                int64_t rpos = valid_ref ? r->pos : 0; uint32_t sp = 0, prev1 = 0, prev2 = 0, prev_mm = 0, prev2_mm = 0, prev_indel = 0;
                #define SET_NIB(pos, sp2, nib) do { uint64_t bi = (pos) + ((sp2) >> 1); if (((sp2) & 1) == 0) seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0x0F) | (((nib) & 15) << 4)); else seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0xF0) | ((nib) & 15)); } while(0)
                for (int j = 0; j < r->n_cig; j++) {
                    uint32_t c = cigs[r->cig_off + j]; uint32_t op = c & 15, len = c >> 4;
                    if (op == 0 || op == 7 || op == 8) {
                        for (uint32_t k = 0; k < len; k++) {
                            if (sp >= L) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                            int use_r = valid_ref && (uint64_t)rpos < rlen;
                            uint32_t rcode = use_r ? b2_ref_code(rp->seq[roff + rpos]) : 4;
                            uint8_t nib;
                            if (use_r && rcode != 4) {
                                uint32_t ctx = ((prev_mm * 2 + prev2_mm) * 2 + prev_indel) * 4 + rcode;
                                uint32_t p = model_prob(match_counts, ctx, recip);
                                uint8_t is_mm = bdec_bit(&sd, p); model_update(match_counts, ctx, is_mm, COUNT_LIMIT);
                                prev2_mm = prev_mm; prev_indel = 0;
                                if (is_mm == 0) { nib = b2_code_nib((uint8_t)rcode); prev_mm = 0; prev2 = prev1; prev1 = rcode; }
                                else {
                                    prev_mm = 1;
                                    uint32_t bcode = bdec_tree(&sd, mm_counts, rcode * 8, 3, recip, COUNT_LIMIT);
                                    if (bcode > 4) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                                    nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                                    prev2 = prev1; prev1 = bcode;
                                }
                            } else {
                                uint32_t lctx = prev2 * 5 + prev1;
                                uint32_t bcode = bdec_tree(&sd, lit_counts, lctx * 8, 3, recip, COUNT_LIMIT);
                                if (bcode > 4) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                                nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                                prev2 = prev1; prev1 = bcode; prev_mm = 0;
                            }
                            SET_NIB(seq_pos, sp, nib); rpos++; sp++;
                        }
                    } else if (op == 1) {
                        for (uint32_t k = 0; k < len; k++) {
                            if (sp >= L) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                            uint32_t lctx = prev2 * 5 + prev1;
                            uint32_t bcode = bdec_tree(&sd, lit_counts, lctx * 8, 3, recip, COUNT_LIMIT);
                            if (bcode > 4) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                            uint8_t nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                            SET_NIB(seq_pos, sp, nib); prev2 = prev1; prev1 = bcode; sp++;
                        }
                        prev_indel = 1;
                    } else if (op == 4) {
                        for (uint32_t k = 0; k < len; k++) {
                            if (sp >= L) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                            if ((clip_pos >> 1) >= clip_len) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                            uint8_t byte = clip_buf[clip_pos >> 1];
                            uint8_t nib = (clip_pos & 1) ? (byte & 15) : (byte >> 4);
                            clip_pos++;
                            SET_NIB(seq_pos, sp, nib); sp++;
                        }
                    } else if (op == 2 || op == 3) { rpos += len; prev_indel = 1; }
                }
                while (sp < L) {
                    uint32_t lctx = prev2 * 5 + prev1;
                    uint32_t bcode = bdec_tree(&sd, lit_counts, lctx * 8, 3, recip, COUNT_LIMIT);
                    if (bcode > 4) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
                    uint8_t nib = bcode == 4 ? (uint8_t)bdec_raw_bits(&sd, 4) : b2_code_nib((uint8_t)bcode);
                    SET_NIB(seq_pos, sp, nib); prev2 = prev1; prev1 = bcode; sp++;
                }
                #undef SET_NIB
                seq_pos += nb;
            }
            if ((clip_pos + 1) / 2 != clip_len) { free(match_counts); free(mm_counts); free(lit_counts); goto fail; }
            free(match_counts); free(mm_counts); free(lit_counts);
            if (sd.over) goto fail;
            }
        } else {
            if (sec_method[SEC_SEQ] == METHOD_ZSTD) {
                if (ZSTD_decompress(seq_nib, total_seq_bytes ? total_seq_bytes : 1, bd->sec_ptr[SEC_SEQ], sec_comp[SEC_SEQ]) != total_seq_bytes) goto fail;
            } else if (sec_method[SEC_SEQ] == METHOD_RAW) {
                if (sec_comp[SEC_SEQ] != total_seq_bytes) goto fail;
                memcpy(seq_nib, bd->sec_ptr[SEC_SEQ], total_seq_bytes);
            } else goto fail;
            for (uint64_t i = 0; i < n_recs; i++) { recs[i].seq_off = seq_pos; seq_pos += ((uint64_t)recs[i].l_seq + 1) / 2; }
        }
        // dedupe fill-in (SEQ)
        for (int j = 0; j < n_dedup; j++) {
            uint32_t ri = dedup_rec[j], pi = dedup_prim[j];
            Rec *r = &recs[ri]; Rec *pr = &recs[pi];
            uint32_t Ls = r->l_seq, off = dedup_off[j]; int rcr = dedup_flags[j] & 1;
            for (uint32_t t = 0; t < Ls; t++) {
                uint32_t pt = rcr ? (off + Ls - 1 - t) : (off + t);
                uint8_t nib = (pt & 1) ? (seq_nib[pr->seq_off + (pt >> 1)] & 15) : (seq_nib[pr->seq_off + (pt >> 1)] >> 4);
                if (rcr) nib = b2_comp_nib(nib);
                uint64_t bi = r->seq_off + (t >> 1);
                if ((t & 1) == 0) seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0x0F) | ((nib & 15) << 4));
                else seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0xF0) | (nib & 15));
            }
        }
        if (gdedup) {
            for (int j = 0; j < n_gdedup; j++) {
                uint32_t gr = gdedup[j].rec, gp = gdedup[j].prim;
                if (gr >= (uint32_t)rec_base && gr < (uint32_t)(rec_base + n_recs) &&
                    gp >= (uint32_t)rec_base && gp < (uint32_t)(rec_base + n_recs)) {
                    uint32_t ri = gr - (uint32_t)rec_base, pi = gp - (uint32_t)rec_base;
                    Rec *r = &recs[ri]; Rec *pr = &recs[pi];
                    uint32_t Ls = r->l_seq, off = gdedup[j].off; int rcr = gdedup[j].flags & 1;
                    if (Ls == 0 || (uint64_t)off + Ls > pr->l_seq) goto fail;
                    for (uint32_t t = 0; t < Ls; t++) {
                        uint32_t pt = rcr ? (off + Ls - 1 - t) : (off + t);
                        uint8_t nib = (pt & 1) ? (seq_nib[pr->seq_off + (pt >> 1)] & 15) : (seq_nib[pr->seq_off + (pt >> 1)] >> 4);
                        if (rcr) nib = b2_comp_nib(nib);
                        uint64_t bi = r->seq_off + (t >> 1);
                        if ((t & 1) == 0) seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0x0F) | ((nib & 15) << 4));
                        else seq_nib[bi] = (uint8_t)((seq_nib[bi] & 0xF0) | (nib & 15));
                    }
                }
            }
        }
        // pad exceptions
        for (int j = 0; j < n_pad; j++) {
            uint32_t ri = pad_idx[j]; if (ri >= n_recs) goto fail;
            Rec *r = &recs[ri]; if (r->l_seq == 0 || (r->l_seq & 1) == 0) goto fail;
            seq_nib[r->seq_off + (r->l_seq - 1) / 2] = (uint8_t)((seq_nib[r->seq_off + (r->l_seq - 1) / 2] & 0xF0) | (pad_val[j] & 15));
        }
        // AUX (decoded before quality so the output layout/QUAL offsets are known)
        if (sec_method[SEC_AUX_MM] != METHOD_AUX || sec_method[SEC_AUX_MD] != METHOD_AUX || sec_method[SEC_AUX_ML] != METHOD_AUX ||
            sec_method[SEC_AUX_REST] != METHOD_AUX || sec_method[SEC_AUX_STRUCT] != METHOD_AUX) goto fail;
        aux_off_arr = (uint32_t*)calloc(n_recs + 1, 4); aux_len_arr = (uint32_t*)calloc(n_recs + 1, 4);
        bd->aux_off_arr = aux_off_arr; bd->aux_len_arr = aux_len_arr;
        if (!aux_off_arr || !aux_len_arr) goto fail;
        {
            uint32_t *rec_name_idx = (uint32_t*)malloc(4 * (n_recs + 1));
            if (!rec_name_idx) goto fail;
            for (uint64_t i = 0; i < n_recs; i++) rec_name_idx[i] = (uint32_t)recs[i].name_off;
            int ar = aux_decode_block(bd->sec_ptr[SEC_AUX_MM], sec_comp[SEC_AUX_MM], bd->sec_ptr[SEC_AUX_MD], sec_comp[SEC_AUX_MD],
                                      bd->sec_ptr[SEC_AUX_ML], sec_comp[SEC_AUX_ML], bd->sec_ptr[SEC_AUX_REST], sec_comp[SEC_AUX_REST],
                                      bd->sec_ptr[SEC_AUX_STRUCT], sec_comp[SEC_AUX_STRUCT],
                                      (int)n_recs, recs, cigs, rp, seq_nib, total_seq_bytes, names_blob, name_off, name_len, rec_name_idx,
                                      bd->ver, aux_out, aux_off_arr, aux_len_arr, &bd->dtoks, &bd->n_dtoks);
            free(rec_name_idx);
            if (ar != 0) goto fail;
        }
        // output layout: absolute QUAL offsets (qualities are written directly into out)
        buf_reserve(out, raw_len); if (out->len > out->cap) goto fail;
        {
            uint64_t cur = has_header ? hdr_raw_len : 0;
            for (uint64_t i = 0; i < n_recs; i++) {
                Rec *r = &recs[i];
                uint32_t ni = (uint32_t)r->name_off;
                uint32_t nml = name_len[ni];
                uint32_t seqb = (r->l_seq + 1) / 2;
                uint64_t bs = 32 + (uint64_t)(nml + 1) + (uint64_t)r->n_cig * 4 + seqb + r->l_seq + aux_len_arr[i];
                r->qual_off = cur + 4 + 32 + (nml + 1) + (uint64_t)r->n_cig * 4 + seqb;
                cur += 4 + bs;
            }
            if (cur != raw_len) goto fail;
        }
        // QUAL
        if (sec_method[SEC_QUAL] != METHOD_QUAL || sec_comp[SEC_QUAL] < 9) goto fail;
        {
            const uint8_t *qs = bd->sec_ptr[SEC_QUAL];
            uint8_t qflags = qs[0]; if (qflags & ~1) goto fail;
            uint32_t qbin_len = rd_u32(qs, 1), qfreq_len = rd_u32(qs, 5);
            if (9 + (uint64_t)qbin_len + qfreq_len != sec_comp[SEC_QUAL]) goto fail;
            if ((qflags & 1) != has_esc) goto fail;
            if (!skip_qual_all) {
                if (qual_job_init(&bd->qjob, m, qs + 9 + qbin_len, qfreq_len, qs + 9, qbin_len, qual_esc, n_esc, qual_stats, n_qstats, has_esc,
                                  recs, (int)n_recs, cigs, rp, seq_nib, total_seq_bytes, skip_qual, out->p, raw_len) != 0) goto fail;
            }
        }
    }
    return 0;
fail:
    return -1;
}

static int bamz2_decode_block_finish(BlockDec *bd) {
    Buf *out = bd->out;
    Rec *recs = bd->recs; uint32_t *cigs = bd->cigs;
    uint8_t *seq_nib = bd->seq_nib;
    uint8_t *names_blob = bd->names_blob; uint32_t *name_off = bd->name_off; uint16_t *name_len = bd->name_len;
    uint32_t *dedup_rec = bd->dedup_rec, *dedup_prim = bd->dedup_prim, *dedup_off = bd->dedup_off; uint8_t *dedup_flags = bd->dedup_flags;
    int n_dedup = bd->n_dedup;
    uint64_t n_recs = bd->n_recs, raw_len = bd->raw_len;
    uint32_t *aux_off_arr = bd->aux_off_arr, *aux_len_arr = bd->aux_len_arr;
    Buf *aux_out = &bd->aux_out;
    uint32_t *bin_idx = bd->bin_idx; uint16_t *bin_val = bd->bin_val; int n_bin = bd->n_bin;
    int has_header = bd->has_header;
    const uint8_t *hdr_src = bd->hdr_src; size_t hdr_clen = bd->hdr_clen, hdr_raw_len = bd->hdr_raw_len; uint8_t hdr_method = bd->hdr_method;
    if (!aux_off_arr || !aux_len_arr) return -1;
    // QUAL dedup fill-in (qualities are already in the output buffer)
    for (int j = 0; !bd->skip_qual_all && j < n_dedup; j++) {
        if (!(dedup_flags[j] & 2)) continue;
        uint32_t ri = dedup_rec[j], pi = dedup_prim[j];
        Rec *r = &recs[ri]; Rec *pr = &recs[pi];
        uint32_t Ls = r->l_seq, off = dedup_off[j]; int rcr = dedup_flags[j] & 1;
        for (uint32_t t = 0; t < Ls; t++) {
            uint32_t pt = rcr ? (off + Ls - 1 - t) : (off + t);
            out->p[r->qual_off + t] = out->p[pr->qual_off + pt];
        }
    }
    // assemble raw BAM block
    out->len = 0;
    if (has_header) {
        if (hdr_method == METHOD_ZSTD) {
            buf_reserve(out, hdr_raw_len); if (out->len > out->cap) return -1; out->len = hdr_raw_len;
            if (ZSTD_decompress(out->p, hdr_raw_len, hdr_src, hdr_clen) != hdr_raw_len) return -1;
        } else if (hdr_method == METHOD_RAW) {
            if (hdr_clen != hdr_raw_len) return -1;
            buf_putn(out, hdr_src, hdr_clen);
        } else return -1;
    }
    for (uint64_t i = 0; i < n_recs; i++) {
        Rec *r = &recs[i];
        uint32_t ni = (uint32_t)r->name_off;
        uint32_t nml = name_len[ni];
        uint64_t rlen = b2_ref_span(cigs + r->cig_off, r->n_cig);
        uint16_t bin = b2_reg2bin(r->pos, (int64_t)r->pos + (int64_t)rlen);
        for (int j = 0; j < n_bin; j++) if (bin_idx[j] == i) { bin = bin_val[j]; break; }
        uint32_t seqb = (r->l_seq + 1) / 2;
        uint32_t bs = 32 + (nml + 1) + r->n_cig * 4 + seqb + r->l_seq + aux_len_arr[i];
        buf_put_u32(out, bs);
        buf_put_u32(out, (uint32_t)r->ref_id); buf_put_u32(out, (uint32_t)r->pos);
        buf_put(out, (uint8_t)(nml + 1)); buf_put(out, r->mapq); buf_put_u16(out, bin);
        buf_put_u16(out, r->n_cig); buf_put_u16(out, r->flag); buf_put_u32(out, r->l_seq);
        buf_put_u32(out, (uint32_t)r->nref); buf_put_u32(out, (uint32_t)r->npos); buf_put_u32(out, (uint32_t)r->tlen);
        buf_putn(out, names_blob + name_off[ni], nml); buf_put(out, 0);
        for (uint32_t j = 0; j < r->n_cig; j++) buf_put_u32(out, cigs[r->cig_off + j]);
        if (seqb) buf_putn(out, seq_nib + r->seq_off, seqb);
        if (r->l_seq) { buf_reserve(out, r->l_seq); if (out->len > out->cap || r->l_seq > out->cap - out->len) return -1; if (bd->skip_qual_all) memset(out->p + out->len, 0, r->l_seq); out->len += r->l_seq; }
        size_t aux_start = out->len;
        if (aux_len_arr[i]) buf_putn(out, aux_out->p + aux_off_arr[i], aux_len_arr[i]);
        if (bd->n_dtoks > 0) {
            if (!bd->defer_ctx || bd->defer_slot < 0 || bd->defer_slot >= bd->defer_ctx->nslots) return -1;
            MmDeferList *dl = &bd->defer_ctx->lists[bd->defer_slot];
            for (int t = 0; t < bd->n_dtoks; t++) {
                MmDeferTok *dt = &bd->dtoks[t];
                if (dt->rec_local != (uint32_t)i) continue;
                MmDeferEnt ent; memset(&ent, 0, sizeof(ent));
                ent.out_off = (uint64_t)aux_start + dt->aux_rel_off;
                ent.len = dt->len; ent.prim = dt->prim; ent.nparts = dt->nparts;
                for (int pi = 0; pi < dt->nparts && pi < MM6_MAX_PARTS; pi++) { ent.hlen[pi] = dt->hlen[pi]; memcpy(ent.hdr[pi], dt->hdr[pi], sizeof(ent.hdr[pi])); ent.nnums[pi] = dt->nnums[pi]; }
                if (mm_defer_push(dl, &ent) != 0) return -1;
            }
        }
    }
    if (out->len != raw_len) return -1;
    return 0;
}

static int decode_block_core_ex(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base, MmDeferCtx *ctx, int slot, const DedupEnt *gdedup, int n_gdedup, int skip_qual, int team_size) {
    BlockDec *bd = (BlockDec*)calloc(1, sizeof(BlockDec));
    if (!bd) return -1;
    int rc = -1;
    if (bamz2_decode_block_prepare(bd, m, comp, comp_len, ref, out, rec_base, NULL, 0, ctx, slot, gdedup, n_gdedup, skip_qual) == 0) {
        int qr = 0;
        if (!skip_qual) {
            if (team_size > 1) qr = qual_decode_one_team(&bd->qjob, m, team_size);
            else qr = qual_decode_one(&bd->qjob, m);
        }
        if (qr == 0) rc = bamz2_decode_block_finish(bd);
    }
    block_dec_free(bd);
    free(bd);
    return rc;
}
static int decode_block_core(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base, MmDeferCtx *ctx, int slot) {
    return decode_block_core_ex(m, comp, comp_len, ref, out, rec_base, ctx, slot, g_gdedup, g_gdedup_n, 0, 1);
}
static int bamz2_decode_block_ex_inner(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base) {
    if (comp_len >= 20 && memcmp(comp, "BAMZ", 4) == 0 && comp[4] >= BAMZ2_VER_V4 && comp[4] <= BAMZ2_VERSION && (comp[5] & PFLAG_GLOBAL)) return bamz2_decode_block_global_payload(m, comp, comp_len, ref, out, rec_base);
    MmDeferCtx ctx; memset(&ctx, 0, sizeof(ctx));
    mm_defer_ctx_init(&ctx, 1);
    if (!ctx.lists) return -1;
    int rc = decode_block_core(m, comp, comp_len, ref, out, rec_base, &ctx, 0);
    if (rc == 0 && ctx.lists[0].n > 0) {
        MmDeferBase base = { out->p, out->len, (uint32_t)rec_base };
        if (mm_apply_deferred(&ctx, &base, 1) != 0) rc = -1;
    }
    mm_defer_ctx_free(&ctx);
    return rc;
}
static int bamz2_decode_block_ex(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base) {
    if (comp_len >= 5 && memcmp(comp, "BAMZ", 4) == 0 && comp[4] == BAMZ2_VER_V4) {
        Model vm; if (!model_load(&vm, bamz2_model_v4_data, sizeof(bamz2_model_v4_data))) return -1;
        int r = bamz2_decode_block_ex_inner(&vm, comp, comp_len, ref, out, rec_base);
        model_free(&vm);
        return r;
    }
    return bamz2_decode_block_ex_inner(m, comp, comp_len, ref, out, rec_base);
}


static int bamz2_encode_block(const Model *m, const uint8_t *raw, size_t raw_len, const RefData *ref, Buf *pay) { return bamz2_encode_block_ex(m, raw, raw_len, ref, pay, 0); }
static int bamz2_decode_block(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out) { return bamz2_decode_block_ex(m, comp, comp_len, ref, out, 0); }

// ---------- container v4: global AUX streams + global dedupe ----------
static inline void b2_wr_u32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static int block_parse_layout_ex(const uint8_t *pay, size_t pay_len, size_t *hdr_end_out, size_t *st_off_out, size_t *data_off_out, size_t sec_off[N_SECTIONS], uint32_t sec_comp[N_SECTIONS]) {
    if (pay_len < 20 || memcmp(pay, "BAMZ", 4) != 0) return -1;
    uint8_t pflags = pay[5];
    size_t pos = 20;
    if (pflags & 1) { if (pos + 9 > pay_len) return -1; uint32_t cl = rd_u32(pay, pos + 4); pos += 9 + cl; if (pos > pay_len) return -1; }
    if (pflags & 2) { if (pos + 12 > pay_len) return -1; uint32_t nm = rd_u32(pay, pos + 8); pos += 12 + (size_t)nm * 2; if (pos > pay_len) return -1; }
    size_t hdr_end = pos;
    if (pflags & PFLAG_GLOBAL) { if (pos + 4 > pay_len) return -1; uint32_t gl = rd_u32(pay, pos); pos += 4 + gl; if (pos > pay_len) return -1; }
    if (pos + N_SECTIONS * 12 > pay_len) return -1;
    size_t st_off = pos; pos += N_SECTIONS * 12;
    for (int j = 0; j < N_SECTIONS; j++) {
        if (pay[st_off + j*12] != j) return -1;
        sec_comp[j] = rd_u32(pay, st_off + j*12 + 6);
        sec_off[j] = pos;
        if (pos + sec_comp[j] > pay_len) return -1;
        pos += sec_comp[j];
    }
    if (pos != pay_len) return -1;
    *hdr_end_out = hdr_end; *st_off_out = st_off; *data_off_out = st_off + N_SECTIONS * 12;
    return 0;
}

static int block_parse_layout(const uint8_t *pay, size_t pay_len, size_t *st_off_out, size_t *data_off_out, size_t sec_off[N_SECTIONS], uint32_t sec_comp[N_SECTIONS]) {
    size_t hdr_end;
    return block_parse_layout_ex(pay, pay_len, &hdr_end, st_off_out, data_off_out, sec_off, sec_comp);
}

static int block_strip_aux(const uint8_t *pay, size_t pay_len, Buf *out_pay, Buf aux_out[5]) {
    size_t st_off, data_off, sec_off[N_SECTIONS]; uint32_t sec_comp[N_SECTIONS];
    if (block_parse_layout(pay, pay_len, &st_off, &data_off, sec_off, sec_comp) != 0) return -1;
    out_pay->len = 0;
    buf_putn(out_pay, pay, data_off);
    for (int j = 0; j < N_SECTIONS; j++) {
        int gi = -1;
        for (int k = 0; k < 5; k++) if (g_aux_secs[k] == j) gi = k;
        if (gi >= 0) {
            aux_out[gi].len = 0;
            buf_putn(&aux_out[gi], pay + sec_off[j], sec_comp[j]);
            size_t e = st_off + j * 12;
            out_pay->p[e + 1] = AUX_GLOBAL_METHOD;
            for (int z = 2; z < 10; z++) out_pay->p[e + z] = 0;
        } else {
            buf_putn(out_pay, pay + sec_off[j], sec_comp[j]);
        }
    }
    return 0;
}

static int inject_aux_global(const uint8_t *pay, size_t pay_len, const BamzGlobal *g, int bi, Buf *out_pay) {
    size_t hdr_end, st_off, data_off, sec_off[N_SECTIONS]; uint32_t sec_comp[N_SECTIONS];
    if (block_parse_layout_ex(pay, pay_len, &hdr_end, &st_off, &data_off, sec_off, sec_comp) != 0) return -1;
    out_pay->len = 0;
    buf_putn(out_pay, pay, hdr_end);
    out_pay->p[5] &= (uint8_t)~PFLAG_GLOBAL;
    out_pay->p[6] = 0; out_pay->p[7] = 0;
    buf_putn(out_pay, pay + st_off, data_off - st_off);
    for (int j = 0; j < N_SECTIONS; j++) {
        int gi = -1;
        for (int k = 0; k < 5; k++) if (g_aux_secs[k] == j) gi = k;
        size_t e = hdr_end + j * 12;
        if (gi >= 0 && out_pay->p[e + 1] == AUX_GLOBAL_METHOD) {
            if (!g || bi < 0 || (uint32_t)bi >= g->nblocks) return -1;
            uint32_t l = g->aux_len[gi][bi];
            out_pay->p[e + 1] = METHOD_AUX;
            out_pay->p[e + 2] = l & 255; out_pay->p[e + 3] = (l >> 8) & 255; out_pay->p[e + 4] = (l >> 16) & 255; out_pay->p[e + 5] = (l >> 24) & 255;
            out_pay->p[e + 6] = l & 255; out_pay->p[e + 7] = (l >> 8) & 255; out_pay->p[e + 8] = (l >> 16) & 255; out_pay->p[e + 9] = (l >> 24) & 255;
            buf_putn(out_pay, g->aux_ptr[gi][bi], l);
        } else {
            buf_putn(out_pay, pay + sec_off[j], sec_comp[j]);
        }
    }
    return 0;
}

static int extract_global(const uint8_t *pay, size_t pay_len, const uint8_t **gs_out, size_t *gs_len_out) {
    if (pay_len < 20 || memcmp(pay, "BAMZ", 4) != 0) return -1;
    uint8_t pflags = pay[5];
    if (!(pflags & PFLAG_GLOBAL)) return -1;
    size_t pos = 20;
    if (pflags & 1) { if (pos + 9 > pay_len) return -1; uint32_t cl = rd_u32(pay, pos + 4); pos += 9 + cl; if (pos > pay_len) return -1; }
    if (pflags & 2) { if (pos + 12 > pay_len) return -1; uint32_t nm = rd_u32(pay, pos + 8); pos += 12 + (size_t)nm * 2; if (pos > pay_len) return -1; }
    if (pos + 4 > pay_len) return -1;
    uint32_t gl = rd_u32(pay, pos); pos += 4;
    if (pos + gl > pay_len) return -1;
    *gs_out = pay + pos; *gs_len_out = gl;
    return 0;
}

static int parse_global(const uint8_t *gs, size_t gs_len, uint32_t nblocks, BamzGlobal *g) {
    memset(g, 0, sizeof(*g));
    if (gs_len < 4) return -1;
    if (rd_u32(gs, 0) != 5) return -1;
    g->nblocks = nblocks;
    size_t gp = 4;
    for (int k = 0; k < 5; k++) {
        if (gp + 9 > gs_len) return -1;
        uint32_t total = rd_u32(gs, gp), clen = rd_u32(gs, gp + 4); uint8_t method = gs[gp + 8]; gp += 9;
        if (gp + clen > gs_len) return -1;
        g->aux_total[k] = total;
        g->aux_blob[k] = (uint8_t*)malloc(total ? total : 1);
        if (!g->aux_blob[k]) return -1;
        if (method == 1) { if (ZSTD_decompress(g->aux_blob[k], total, gs + gp, clen) != total) return -1; }
        else if (method == 0) { if (clen != total) return -1; if (total) memcpy(g->aux_blob[k], gs + gp, total); }
        else if (method == 2) { if (total == 0 || sf_lzma_alone_decompress(gs + gp, clen, g->aux_blob[k], total) != 0) return -1; }
        else return -1;
        gp += clen;
        if (gp + 4 * (size_t)nblocks > gs_len) return -1;
        g->aux_len[k] = (uint32_t*)malloc(4 * (size_t)nblocks);
        g->aux_ptr[k] = (const uint8_t**)malloc(sizeof(uint8_t*) * (size_t)nblocks);
        if (!g->aux_len[k] || !g->aux_ptr[k]) return -1;
        size_t off = 0;
        for (uint32_t bi = 0; bi < nblocks; bi++) {
            uint32_t l = rd_u32(gs, gp); gp += 4;
            if (off + l > total) return -1;
            g->aux_len[k][bi] = l; g->aux_ptr[k][bi] = g->aux_blob[k] + off; off += l;
        }
        if (off != total) return -1;
    }
    {
        if (gp + 13 > gs_len) return -1;
        uint32_t n_plan = rd_u32(gs, gp), raw_len = rd_u32(gs, gp + 4), clen = rd_u32(gs, gp + 8);
        uint8_t method = gs[gp + 12]; gp += 13;
        if (gp + clen > gs_len) return -1;
        if (n_plan > 0) {
            uint8_t *pbuf = (uint8_t*)malloc(raw_len ? raw_len : 1);
            if (!pbuf) return -1;
            if (method == 1) { if (ZSTD_decompress(pbuf, raw_len, gs + gp, clen) != raw_len) { free(pbuf); return -1; } }
            else if (method == 0) { if (clen != raw_len) { free(pbuf); return -1; } memcpy(pbuf, gs + gp, raw_len); }
            else { free(pbuf); return -1; }
            Rd r = { pbuf, raw_len, 0, 0 };
            if (rd_varint(&r) != n_plan) { free(pbuf); return -1; }
            g->dedup_plan = (DedupEnt*)malloc(sizeof(DedupEnt) * (size_t)n_plan);
            if (!g->dedup_plan) { free(pbuf); return -1; }
            for (uint32_t j = 0; j < n_plan; j++) {
                uint64_t ri = rd_varint(&r), pi = rd_varint(&r), of = rd_varint(&r);
                if (r.pos >= r.len) { free(pbuf); return -1; }
                g->dedup_plan[j] = (DedupEnt){(uint32_t)ri, (uint32_t)pi, (uint32_t)of, r.d[r.pos++]};
                if (g->dedup_plan[j].flags & ~3) { free(pbuf); return -1; }
            }
            if (r.pos != r.len) { free(pbuf); return -1; }
            g->n_dedup = (int)n_plan;
            free(pbuf);
        }
        gp += clen;
    }
    if (gp != gs_len) return -1;
    return 0;
}

static int lzma_comp(const uint8_t *src, size_t len, Buf *out) {
    size_t cap = len + len / 8 + 4096;
    buf_init(out, cap);
    if (!out->p) return -1;
    out->len = cap;
    size_t olen = 0;
    if (sf_lzma_alone_compress_ex(src, len, out->p, cap, &olen, 16u << 20, 3, 0, 2, 273, 1, 0) != 0) { buf_free(out); return -1; }
    out->len = olen;
    return 0;
}
static int build_global(Buf *pays, int nblocks, const DedupEnt *plan, int n_plan, Buf *gs) {
    Buf *auxb = (Buf*)calloc((size_t)nblocks * 5, sizeof(Buf));
    if (!auxb) return -1;
    for (int bi = 0; bi < nblocks; bi++) {
        Buf stripped; buf_init(&stripped, pays[bi].len);
        if (block_strip_aux(pays[bi].p, pays[bi].len, &stripped, &auxb[bi * 5]) != 0) { buf_free(&stripped); for (int i = 0; i < nblocks * 5; i++) buf_free(&auxb[i]); free(auxb); return -1; }
        buf_free(&pays[bi]); pays[bi] = stripped;
    }
    Buf cat[5]; for (int k = 0; k < 5; k++) buf_init(&cat[k], 1 << 16);
    uint32_t *lens[5];
    for (int k = 0; k < 5; k++) {
        lens[k] = (uint32_t*)malloc(4 * (size_t)nblocks);
        for (int bi = 0; bi < nblocks; bi++) {
            Buf *b = &auxb[bi * 5 + k];
            lens[k][bi] = (uint32_t)b->len;
            if (b->len) buf_putn(&cat[k], b->p, b->len);
        }
    }
    gs->len = 0;
    buf_put_u32(gs, 5);
    for (int k = 0; k < 5; k++) {
        Buf comp; buf_init(&comp, 1024);
        uint8_t method = 0; uint32_t clen = (uint32_t)cat[k].len;
        if (cat[k].len > 0 && zstd_comp(cat[k].p, cat[k].len, &comp, ZSTD_LEVEL) == 0 && comp.len < cat[k].len) { method = 1; clen = (uint32_t)comp.len; }
        if (cat[k].len >= 1024) {
            Buf lz; if (lzma_comp(cat[k].p, cat[k].len, &lz) == 0) {
                if (lz.len < clen) { buf_free(&comp); comp = lz; method = 2; clen = (uint32_t)lz.len; }
                else buf_free(&lz);
            }
        }
        buf_put_u32(gs, (uint32_t)cat[k].len);
        buf_put_u32(gs, clen);
        buf_put(gs, method);
        if (method == 1 || method == 2) buf_putn(gs, comp.p, clen); else if (clen) buf_putn(gs, cat[k].p, clen);
        for (int bi = 0; bi < nblocks; bi++) buf_put_u32(gs, lens[k][bi]);
        g_sec_total[g_aux_secs[k]] = clen;
        buf_free(&comp);
    }
    {
        Buf pb; buf_init(&pb, 1024);
        buf_put_varint(&pb, (uint64_t)n_plan);
        for (int j = 0; j < n_plan; j++) {
            buf_put_varint(&pb, plan[j].rec); buf_put_varint(&pb, plan[j].prim);
            buf_put_varint(&pb, plan[j].off); buf_put(&pb, plan[j].flags);
        }
        Buf comp; buf_init(&comp, 1024);
        uint8_t method = 0; uint32_t clen = (uint32_t)pb.len;
        if (pb.len > 0 && zstd_comp(pb.p, pb.len, &comp, ZSTD_LEVEL) == 0 && comp.len < pb.len) { method = 1; clen = (uint32_t)comp.len; }
        buf_put_u32(gs, (uint32_t)n_plan);
        buf_put_u32(gs, (uint32_t)pb.len);
        buf_put_u32(gs, clen);
        buf_put(gs, method);
        if (method == 1) buf_putn(gs, comp.p, clen); else if (clen) buf_putn(gs, pb.p, clen);
        buf_free(&comp); buf_free(&pb);
    }
    for (int k = 0; k < 5; k++) { buf_free(&cat[k]); free(lens[k]); }
    for (int i = 0; i < nblocks * 5; i++) buf_free(&auxb[i]);
    free(auxb);
    return 0;
}

static int embed_global(Buf *pay, const uint8_t *gs, size_t gs_len, uint32_t nblocks, Buf *out) {
    size_t hdr_end, st_off, data_off, sec_off[N_SECTIONS]; uint32_t sec_comp[N_SECTIONS];
    if (block_parse_layout_ex(pay->p, pay->len, &hdr_end, &st_off, &data_off, sec_off, sec_comp) != 0) return -1;
    out->len = 0;
    buf_putn(out, pay->p, hdr_end);
    out->p[5] |= PFLAG_GLOBAL;
    out->p[6] = (uint8_t)(nblocks & 255); out->p[7] = (uint8_t)((nblocks >> 8) & 255);
    buf_put_u32(out, (uint32_t)gs_len);
    buf_putn(out, gs, gs_len);
    buf_putn(out, pay->p + st_off, pay->len - st_off);
    return 0;
}

static int apply_global_dedup(Buf *outs, int nblocks, const DedupEnt *plan, int n_plan);
static int bamz2_decode_block_global_payload(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base) {
    const uint8_t *gs; size_t gs_len;
    if (extract_global(comp, comp_len, &gs, &gs_len) != 0) return -1;
    uint32_t nblocks = rd_u16(comp, 6);
    if (nblocks == 0) return -1;
    BamzGlobal g;
    if (parse_global(gs, gs_len, nblocks, &g) != 0) { free_global(&g); return -1; }
    Buf full; buf_init(&full, comp_len + 4096);
    int r = inject_aux_global(comp, comp_len, &g, 0, &full);
    if (r == 0) {
        const DedupEnt *saved = g_gdedup; int saved_n = g_gdedup_n;
        if (!g_gdedup && g.dedup_plan) { g_gdedup = g.dedup_plan; g_gdedup_n = g.n_dedup; }
        r = bamz2_decode_block_ex(m, full.p, full.len, ref, out, rec_base);
        if (g_gdedup != saved) { g_gdedup = saved; g_gdedup_n = saved_n; }
    }
    if (r == 0 && g.dedup_plan && g.n_dedup > 0) {
        uint32_t n_recs = rd_u32(comp, 8);
        DedupEnt *fp = (DedupEnt*)malloc(sizeof(DedupEnt) * (size_t)g.n_dedup);
        if (!fp) r = -1;
        else {
            int nf = 0;
            for (int j = 0; j < g.n_dedup; j++) if (g.dedup_plan[j].rec < n_recs && g.dedup_plan[j].prim < n_recs) fp[nf++] = g.dedup_plan[j];
            if (nf > 0 && apply_global_dedup(out, 1, fp, nf) != 0) r = -1;
            free(fp);
        }
    }
    buf_free(&full);
    free_global(&g);
    return r;
}

static int bamz2_decode_block_global_ctx(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base, const BamzGlobal *g, int bi, MmDeferCtx *dctx, int dslot, int allow_global_payload) {
    if (allow_global_payload && comp_len >= 20 && memcmp(comp, "BAMZ", 4) == 0 && comp[4] >= BAMZ2_VER_V4 && comp[4] <= BAMZ2_VERSION && (comp[5] & PFLAG_GLOBAL)) {
        return bamz2_decode_block_global_payload(m, comp, comp_len, ref, out, rec_base);
    }
    if (!g) return decode_block_core(m, comp, comp_len, ref, out, rec_base, dctx, dslot);
    Buf full; buf_init(&full, comp_len + 4096);
    int r = inject_aux_global(comp, comp_len, g, bi, &full);
    if (r == 0) r = decode_block_core(m, full.p, full.len, ref, out, rec_base, dctx, dslot);
    buf_free(&full);
    return r;
}
static int bamz2_decode_block_global(const Model *m, const uint8_t *comp, size_t comp_len, const RefData *ref, Buf *out, int rec_base, const BamzGlobal *g, int bi) {
    if (comp_len >= 20 && memcmp(comp, "BAMZ", 4) == 0 && comp[4] >= BAMZ2_VER_V4 && comp[4] <= BAMZ2_VERSION && (comp[5] & PFLAG_GLOBAL)) {
        return bamz2_decode_block_global_payload(m, comp, comp_len, ref, out, rec_base);
    }
    if (!g) return bamz2_decode_block_ex(m, comp, comp_len, ref, out, rec_base);
    Buf full; buf_init(&full, comp_len + 4096);
    int r = inject_aux_global(comp, comp_len, g, bi, &full);
    if (r == 0) r = bamz2_decode_block_ex(m, full.p, full.len, ref, out, rec_base);
    buf_free(&full);
    return r;
}

static int apply_global_dedup(Buf *outs, int nblocks, const DedupEnt *plan, int n_plan) {
    if (!plan || n_plan <= 0) return 0;
    int *blk_nrecs = (int*)calloc((size_t)nblocks + 1, sizeof(int));
    Rec **blk_recs = (Rec**)calloc((size_t)nblocks + 1, sizeof(Rec*));
    uint32_t **blk_cigs = (uint32_t**)calloc((size_t)nblocks + 1, sizeof(uint32_t*));
    int *pref = (int*)calloc((size_t)nblocks + 2, sizeof(int));
    if (!blk_nrecs || !blk_recs || !blk_cigs || !pref) { free(blk_nrecs); free(blk_recs); free(blk_cigs); free(pref); return -1; }
    int total = 0, rc = -1;
    for (int bi = 0; bi < nblocks; bi++) {
        uint64_t hdr = b2_bam_header_len(outs[bi].p, outs[bi].len);
        uint32_t ncig = 0;
        int nr = b2_parse_records(outs[bi].p, outs[bi].len, hdr, &blk_recs[bi], &blk_cigs[bi], &ncig);
        if (nr < 0) goto done;
        blk_nrecs[bi] = nr; total += nr; pref[bi + 1] = total;
    }
    for (int j = 0; j < n_plan; j++) {
        uint32_t gr = plan[j].rec, gp = plan[j].prim, off = plan[j].off; uint8_t fl = plan[j].flags;
        if (gr >= (uint32_t)total || gp >= (uint32_t)total) goto done;
        int rb = 0; while (rb < nblocks && gr >= (uint32_t)pref[rb + 1]) rb++;
        int pb = 0; while (pb < nblocks && gp >= (uint32_t)pref[pb + 1]) pb++;
        if (rb >= nblocks || pb >= nblocks) goto done;
        Rec *rr = &blk_recs[rb][gr - (uint32_t)pref[rb]], *pr = &blk_recs[pb][gp - (uint32_t)pref[pb]];
        uint8_t *rraw = outs[rb].p, *praw = outs[pb].p;
        uint32_t Ls = rr->l_seq; int rcr = fl & 1;
        if (Ls == 0 || (uint64_t)off + Ls > pr->l_seq) goto done;
        for (uint32_t t = 0; t < Ls; t++) {
            uint32_t pt = rcr ? (off + Ls - 1 - t) : (off + t);
            uint8_t np = (pt & 1) ? (praw[pr->seq_off + (pt >> 1)] & 15) : (praw[pr->seq_off + (pt >> 1)] >> 4);
            if (rcr) np = b2_comp_nib(np);
            uint8_t *dst = rraw + rr->seq_off + (t >> 1);
            if (t & 1) *dst = (uint8_t)((*dst & 0xF0) | np);
            else *dst = (uint8_t)((*dst & 0x0F) | (np << 4));
        }
        if (fl & 2) {
            for (uint32_t t = 0; t < Ls; t++) {
                uint32_t pt = rcr ? (off + Ls - 1 - t) : (off + t);
                rraw[rr->qual_off + t] = praw[pr->qual_off + pt];
            }
        }
    }
    rc = 0;
done:
    for (int bi = 0; bi < nblocks; bi++) { free(blk_recs[bi]); free(blk_cigs[bi]); }
    free(blk_nrecs); free(blk_recs); free(blk_cigs); free(pref);
    return rc;
}

typedef struct {
    const Model *m; const uint8_t *raw; const uint64_t *boff; const int *bstart; int nblocks; const RefData *ref;
    Buf *pays; volatile int next; volatile int fail;
} B2EncJob;
static void *b2_enc_worker(void *arg) {
    B2EncJob *j = (B2EncJob*)arg;
    for (;;) {
        int bi = __sync_fetch_and_add(&j->next, 1);
        if (bi >= j->nblocks) break;
        uint64_t a = j->boff[bi], b = j->boff[bi + 1];
        buf_init(&j->pays[bi], 1 << 16);
        if (bamz2_encode_block_ex(j->m, j->raw + a, (size_t)(b - a), j->ref, &j->pays[bi], j->bstart[bi]) != 0) { j->fail = 1; break; }
    }
    return NULL;
}

typedef struct {
    const Model *m; const uint8_t *const *pays; const uint32_t *lens; const uint32_t *raw_lens; const int *rec_bases;
    int nblocks; const RefData *ref; const BamzGlobal *g; uint8_t *out; const uint64_t *boff; volatile int next; volatile int fail;
    MmDeferCtx *dctx;
} B2DecJob;
static void *b2_dec_worker(void *arg) {
    B2DecJob *j = (B2DecJob*)arg;
    Buf local; buf_init(&local, 1 << 16);
    for (;;) {
        int bi = __sync_fetch_and_add(&j->next, 1);
        if (bi >= j->nblocks) break;
        local.len = 0;
        if (local.cap < (size_t)j->raw_lens[bi] + 16) { buf_free(&local); buf_init(&local, j->raw_lens[bi] + 16); }
        if (bamz2_decode_block_global_ctx(j->m, j->pays[bi], j->lens[bi], j->ref, &local, j->rec_bases[bi], j->g, bi, j->dctx, bi, 0) != 0 || local.len != j->raw_lens[bi]) { j->fail = 1; break; }
        memcpy(j->out + j->boff[bi], local.p, local.len);
    }
    buf_free(&local);
    return NULL;
}

typedef struct {
    const Model *m; const uint8_t *const *pays; const uint32_t *lens; const uint32_t *raw_lens; const int *rec_bases;
    int nblocks; const RefData *ref; const BamzGlobal *g; int have_g; uint8_t *out; const uint64_t *boff;
    int nt; volatile int fail; MmDeferCtx *dctx;
} B2BatchJob;
typedef struct { B2BatchJob *job; int tid; } B2BatchArg;
static void *b2_dec_batch_worker(void *arg) {
    B2BatchArg *a = (B2BatchArg*)arg;
    B2BatchJob *j = a->job;
    int tid = a->tid;
    SmeWork sw;
    if (!sme_work_init(&sw, j->m, 16)) { j->fail = 1; return NULL; }
    Model v4m; int v4_loaded = 0;
    const Model *wm = j->m;
    if (j->nblocks > 0 && j->lens[0] >= 5 && memcmp(j->pays[0], "BAMZ", 4) == 0 && j->pays[0][4] == BAMZ2_VER_V4) {
        if (!model_load(&v4m, bamz2_model_v4_data, sizeof(bamz2_model_v4_data))) { j->fail = 1; sme_work_free(&sw); return NULL; }
        v4_loaded = 1; wm = &v4m;
    }
    BlockDec *bds[16]; Buf outs[16];
    for (int k = 0; k < 16; k++) { bds[k] = NULL; memset(&outs[k], 0, sizeof(Buf)); }
    for (int base = tid; base < j->nblocks; base += j->nt * 16) {
        int C = 0;
        for (int k = 0; k < 16; k++) {
            int bi = base + k * j->nt;
            if (bi >= j->nblocks) break;
            bds[k] = (BlockDec*)calloc(1, sizeof(BlockDec));
            if (!bds[k]) { j->fail = 1; goto cleanup; }
            outs[k].p = j->out + j->boff[bi]; outs[k].len = 0; outs[k].cap = j->raw_lens[bi]; outs[k].fixed = 1;
            C++;
        }
        for (int k = 0; k < C; k++) {
            int bi = base + k * j->nt;
            if (bamz2_decode_block_prepare(bds[k], wm, j->pays[bi], j->lens[bi], j->ref, &outs[k], j->rec_bases[bi], j->have_g ? j->g : NULL, bi, j->dctx, bi, j->have_g && j->g ? j->g->dedup_plan : NULL, j->have_g && j->g ? j->g->n_dedup : 0, 0) != 0) { j->fail = 1; goto cleanup; }
        }
        QualJob *qjs[16];
        for (int k = 0; k < C; k++) qjs[k] = &bds[k]->qjob;
        if (qual_decode_batch(wm, qjs, C, &sw) != 0) { j->fail = 1; goto cleanup; }
        for (int k = 0; k < C; k++) {
            int bi = base + k * j->nt;
            if (bamz2_decode_block_finish(bds[k]) != 0 || outs[k].len != j->raw_lens[bi]) { j->fail = 1; goto cleanup; }
        }
        for (int k = 0; k < C; k++) { block_dec_free(bds[k]); free(bds[k]); bds[k] = NULL; }
    }
cleanup:
    for (int k = 0; k < 16; k++) { if (bds[k]) { block_dec_free(bds[k]); free(bds[k]); } }
    if (v4_loaded) model_free(&v4m);
    sme_work_free(&sw);
    return NULL;
}

static int bamz2_container_encode_buf(const uint8_t *raw, size_t raw_len,
                                      const uint8_t *ref_seq, size_t ref_seq_len,
                                      const uint64_t *ref_off, size_t n_ref,
                                      const uint64_t *ref_len,
                                      const uint16_t *ref_map, size_t n_map,
                                      uint64_t ref_hash,
                                      const uint8_t *model_buf, size_t model_len,
                                      uint32_t block_size, int nthreads,
                                      Buf *result) {
    Model m; if (!model_load(&m, model_buf, model_len)) return -1;
    RefData ref; memset(&ref, 0, sizeof(ref));
    ref.seq = (uint8_t*)ref_seq; ref.seq_len = ref_seq_len; ref.seq_off = (uint64_t*)ref_off; ref.seq_len_arr = (uint64_t*)ref_len;
    ref.n_ref = (uint32_t)n_ref; ref.ref_map = (uint16_t*)ref_map; ref.n_map = (uint32_t)n_map; ref.hash = ref_hash;
    uint64_t hdr_len = b2_bam_header_len(raw, raw_len);
    if (hdr_len == 0 || hdr_len > raw_len) { model_free(&m); return -1; }
    Rec *recs = NULL; uint32_t *cigs = NULL; uint32_t ncig = 0;
    int nrecs = b2_parse_records(raw, raw_len, hdr_len, &recs, &cigs, &ncig);
    if (nrecs < 0) { model_free(&m); return -1; }
    size_t bs = block_size ? (size_t)block_size : (32u << 20);
    uint64_t *boff = (uint64_t*)malloc(8 * ((size_t)nrecs + 2)); int *bstart = (int*)calloc((size_t)nrecs + 2, sizeof(int)); int nblocks = 0;
    if (!boff || !bstart) { free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    { uint64_t cur = hdr_len; boff[0] = 0; int start = 0;
      for (int i = 0; i < nrecs; i++) {
        uint64_t rsz = 4 + 32 + recs[i].name_len + 1 + (uint64_t)recs[i].n_cig * 4 + ((uint64_t)recs[i].l_seq + 1) / 2 + recs[i].l_seq + recs[i].aux_len;
        if (cur + rsz > bs && i > start) { boff[++nblocks] = recs[i].rec_off; bstart[nblocks] = i; start = i; cur = 0; }
        cur += rsz;
        if (i == nrecs - 1) boff[++nblocks] = recs[i].aux_off + recs[i].aux_len;
      }
      if (nblocks == 0) { boff[1] = hdr_len; nblocks = 1; }
    }
    DedupEnt *gplan = NULL; int n_gplan = 0;
    if (compute_global_dedup(raw, recs, nrecs, cigs, &gplan, &n_gplan) != 0) { free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    int *mm_rec_prim = (int*)malloc(4 * ((size_t)nrecs + 1));
    if (!mm_rec_prim || build_mm_rec_prim(raw, recs, nrecs, mm_rec_prim) != 0) { free(mm_rec_prim); free(gplan); free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    MmEncCtx mmc; mmc.raw = raw; mmc.recs = recs; mmc.n_recs = nrecs; mmc.rec_prim = mm_rec_prim;
    Buf *pays = (Buf*)calloc((size_t)nblocks, sizeof(Buf));
    if (!pays) { free(mm_rec_prim); free(gplan); free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    g_aux_raw = 1; g_gdedup = gplan; g_gdedup_n = n_gplan; g_mm_enc = &mmc;
    ClipIndex *clip_ix = NULL;
    if (ref.seq && ref.seq_len > 0 && ref.n_ref > 0 && ref.n_ref <= 16) {
        int any_map = 0;
        for (uint32_t i = 0; i < ref.n_map; i++) if (ref.ref_map[i] != 0xFFFF) { any_map = 1; break; }
        if (any_map) { clip_ix = clip_index_build(&ref); ref.clip_index = clip_ix; }
    }
    int fail = 0;
    int nt = nthreads < 1 ? 1 : (nthreads > 16 ? 16 : nthreads);
    if (nt > nblocks) nt = nblocks;
    if (nt <= 1) {
        for (int bi = 0; bi < nblocks; bi++) {
            uint64_t a = boff[bi], b = boff[bi + 1];
            buf_init(&pays[bi], 1 << 16);
            if (bamz2_encode_block_ex(&m, raw + a, (size_t)(b - a), &ref, &pays[bi], bstart[bi]) != 0) { fail = 1; break; }
        }
    } else {
        B2EncJob job = { &m, raw, boff, bstart, nblocks, &ref, pays, 0, 0 };
        pthread_t th[16];
        for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, b2_enc_worker, &job);
        for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
        fail = job.fail;
    }
    g_aux_raw = 0; g_gdedup = NULL; g_gdedup_n = 0; g_mm_enc = NULL;
    clip_index_free(clip_ix); ref.clip_index = NULL;
    if (fail) { for (int bi = 0; bi < nblocks; bi++) buf_free(&pays[bi]); free(pays); free(mm_rec_prim); free(gplan); free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    Buf gs; buf_init(&gs, 1 << 16);
    if (build_global(pays, nblocks, gplan, n_gplan, &gs) != 0) { buf_free(&gs); for (int bi = 0; bi < nblocks; bi++) buf_free(&pays[bi]); free(pays); free(mm_rec_prim); free(gplan); free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    Buf p0; buf_init(&p0, pays[0].len + gs.len + 16);
    if (embed_global(&pays[0], gs.p, gs.len, (uint32_t)nblocks, &p0) != 0) { buf_free(&p0); buf_free(&gs); for (int bi = 0; bi < nblocks; bi++) buf_free(&pays[bi]); free(pays); free(mm_rec_prim); free(gplan); free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    buf_free(&pays[0]); pays[0] = p0;
    size_t total = 6;
    for (int bi = 0; bi < nblocks; bi++) total += 8 + pays[bi].len;
    buf_init(result, total);
    if (!result->p) { buf_free(&gs); for (int bi = 0; bi < nblocks; bi++) buf_free(&pays[bi]); free(pays); free(mm_rec_prim); free(gplan); free(boff); free(bstart); free(recs); free(cigs); model_free(&m); return -1; }
    buf_putn(result, "B4", 2);
    buf_put_u32(result, (uint32_t)nblocks);
    for (int bi = 0; bi < nblocks; bi++) {
        uint32_t rl = pays[bi].len >= 16 ? rd_u32(pays[bi].p, 12) : 0;
        buf_put_u32(result, rl); buf_put_u32(result, (uint32_t)pays[bi].len);
        buf_putn(result, pays[bi].p, pays[bi].len);
    }
    buf_free(&gs);
    for (int bi = 0; bi < nblocks; bi++) buf_free(&pays[bi]);
    free(pays); free(mm_rec_prim); free(gplan); free(boff); free(bstart); free(recs); free(cigs); model_free(&m);
    return 0;
}

int64_t bamz2_container_encode(const uint8_t *raw, size_t raw_len,
                               const uint8_t *ref_seq, size_t ref_seq_len,
                               const uint64_t *ref_off, size_t n_ref,
                               const uint64_t *ref_len, size_t ref_len_len,
                               const uint16_t *ref_map, size_t n_map,
                               uint64_t ref_hash,
                               const uint8_t *model_buf, size_t model_len,
                               uint32_t block_size, int nthreads,
                               uint8_t *out, size_t out_cap) {
    (void)ref_len_len;
    Buf result; buf_init(&result, 0);
    if (bamz2_container_encode_buf(raw, raw_len, ref_seq, ref_seq_len, ref_off, n_ref, ref_len, ref_map, n_map, ref_hash, model_buf, model_len, block_size, nthreads, &result) != 0) { buf_free(&result); return -1; }
    if (result.len > out_cap) { buf_free(&result); return -2; }
    memcpy(out, result.p, result.len);
    int64_t n = (int64_t)result.len; buf_free(&result); return n;
}

int64_t bamz2_container_encode_alloc(const uint8_t *raw, size_t raw_len,
                                     const uint8_t *ref_seq, size_t ref_seq_len,
                                     const uint64_t *ref_off, size_t n_ref,
                                     const uint64_t *ref_len, size_t ref_len_len,
                                     const uint16_t *ref_map, size_t n_map,
                                     uint64_t ref_hash,
                                     const uint8_t *model_buf, size_t model_len,
                                     uint32_t block_size, int nthreads) {
    (void)ref_len_len;
    Buf result; buf_init(&result, 0);
    if (bamz2_container_encode_buf(raw, raw_len, ref_seq, ref_seq_len, ref_off, n_ref, ref_len, ref_map, n_map, ref_hash, model_buf, model_len, block_size, nthreads, &result) != 0) { buf_free(&result); return 0; }
    Bamz2Buf *h = (Bamz2Buf*)malloc(sizeof(Bamz2Buf));
    if (!h) { buf_free(&result); return 0; }
    h->p = result.p; h->len = result.len;
    return (int64_t)(intptr_t)h;
}

int64_t bamz2_buf_len(int64_t h) {
    Bamz2Buf *b = (Bamz2Buf*)(intptr_t)h;
    return b ? (int64_t)b->len : -1;
}

int64_t bamz2_buf_copy(int64_t h, uint8_t *dst, size_t cap) {
    Bamz2Buf *b = (Bamz2Buf*)(intptr_t)h;
    if (!b || b->len > cap) return -1;
    memcpy(dst, b->p, b->len);
    return (int64_t)b->len;
}

void bamz2_buf_free(int64_t h) {
    Bamz2Buf *b = (Bamz2Buf*)(intptr_t)h;
    if (b) { free(b->p); free(b); }
}

int64_t bamz2_container_decode(const uint8_t *in, size_t in_len,
                               const uint8_t *ref_seq, size_t ref_seq_len,
                               const uint64_t *ref_off, size_t n_ref,
                               const uint64_t *ref_len, size_t ref_len_len,
                               const uint16_t *ref_map, size_t n_map,
                               uint64_t ref_hash,
                               const uint8_t *model_buf, size_t model_len,
                               int nthreads,
                               uint8_t *out, size_t out_cap) {
    (void)ref_len_len;
    Model m; if (!model_load(&m, model_buf, model_len)) return -1;
    RefData ref; memset(&ref, 0, sizeof(ref));
    ref.seq = (uint8_t*)ref_seq; ref.seq_len = ref_seq_len; ref.seq_off = (uint64_t*)ref_off; ref.seq_len_arr = (uint64_t*)ref_len;
    ref.n_ref = (uint32_t)n_ref; ref.ref_map = (uint16_t*)ref_map; ref.n_map = (uint32_t)n_map; ref.hash = ref_hash;
    if (in_len < 6 || memcmp(in, "B4", 2) != 0) { model_free(&m); return -1; }
    uint32_t nblocks = rd_u32(in, 2);
    if (nblocks == 0 || nblocks > 1000000) { model_free(&m); return -1; }
    const uint8_t **pays = (const uint8_t**)malloc(sizeof(uint8_t*) * nblocks);
    uint32_t *lens = (uint32_t*)malloc(4 * (size_t)nblocks);
    uint32_t *raw_lens = (uint32_t*)malloc(4 * (size_t)nblocks);
    int *rec_bases = (int*)calloc((size_t)nblocks + 1, sizeof(int));
    uint64_t *boff = (uint64_t*)malloc(8 * ((size_t)nblocks + 1));
    if (!pays || !lens || !raw_lens || !rec_bases || !boff) { free(pays); free(lens); free(raw_lens); free(rec_bases); free(boff); model_free(&m); return -1; }
    size_t pos = 6;
    uint64_t total_raw = 0;
    for (uint32_t bi = 0; bi < nblocks; bi++) {
        if (pos + 8 > in_len) { free(pays); free(lens); free(raw_lens); free(rec_bases); free(boff); model_free(&m); return -1; }
        uint32_t rl = rd_u32(in, pos), cl = rd_u32(in, pos + 4); pos += 8;
        if (pos + cl > in_len) { free(pays); free(lens); free(raw_lens); free(rec_bases); free(boff); model_free(&m); return -1; }
        raw_lens[bi] = rl; pays[bi] = in + pos; lens[bi] = cl; pos += cl;
        boff[bi] = total_raw;
        total_raw += rl;
        if (cl >= 12) rec_bases[bi + 1] = rec_bases[bi] + (int)rd_u32(pays[bi], 8);
    }
    boff[nblocks] = total_raw;
    if (pos != in_len || total_raw > out_cap) { free(pays); free(lens); free(raw_lens); free(rec_bases); free(boff); model_free(&m); return -1; }
    if (lens[0] >= 5 && memcmp(pays[0], "BAMZ", 4) == 0 && pays[0][4] == BAMZ2_VER_V4) {
        model_free(&m);
        if (!model_load(&m, bamz2_model_v4_data, sizeof(bamz2_model_v4_data))) { free(pays); free(lens); free(raw_lens); free(rec_bases); free(boff); return -1; }
    }
    BamzGlobal g; memset(&g, 0, sizeof(g));
    int have_g = 0;
    if (lens[0] >= 20 && memcmp(pays[0], "BAMZ", 4) == 0 && (pays[0][5] & PFLAG_GLOBAL)) {
        const uint8_t *gs; size_t gs_len;
        if (extract_global(pays[0], lens[0], &gs, &gs_len) != 0 || parse_global(gs, gs_len, nblocks, &g) != 0) { free_global(&g); free(pays); free(lens); free(raw_lens); free(rec_bases); free(boff); model_free(&m); return -1; }
        have_g = 1;
    }
    g_gdedup = have_g ? g.dedup_plan : NULL; g_gdedup_n = have_g ? g.n_dedup : 0;
    MmDeferCtx dctx; memset(&dctx, 0, sizeof(dctx));
    mm_defer_ctx_init(&dctx, (int)nblocks);
    int fail = dctx.lists ? 0 : 1;
    int nt = nthreads < 1 ? 1 : (nthreads > 16 ? 16 : nthreads);
    if (nt > (int)nblocks) nt = (int)nblocks;
    if (fail) {
    } else if (m.sme_ok) {
        // A batch worker runs one full SME GEMM pass per step over its columns
        // (up to 16 blocks per pass), so total SMOPA work scales with the worker
        // count. When the container has at most 16 blocks, two workers cover it
        // in one pass each and cut total SMOPA work in half versus four sparse
        // batches; above 16 blocks the extra workers pay for themselves.
        int nw = nt;
        if (nw > 2 && nblocks <= 16) nw = 2;
        B2BatchJob job = { &m, pays, lens, raw_lens, rec_bases, (int)nblocks, &ref, have_g ? &g : NULL, have_g, out, boff, nw, 0, &dctx };
        B2BatchArg args[16];
        pthread_t th[16];
        for (int t = 0; t < nw; t++) { args[t].job = &job; args[t].tid = t; pthread_create(&th[t], NULL, b2_dec_batch_worker, &args[t]); }
        for (int t = 0; t < nw; t++) pthread_join(th[t], NULL);
        fail = job.fail;
    } else if (nt <= 1) {
        Buf local; buf_init(&local, 1 << 16);
        for (uint32_t bi = 0; bi < nblocks; bi++) {
            local.len = 0;
            if (local.cap < (size_t)raw_lens[bi] + 16) { buf_free(&local); buf_init(&local, raw_lens[bi] + 16); }
            if (bamz2_decode_block_global_ctx(&m, pays[bi], lens[bi], &ref, &local, rec_bases[bi], have_g ? &g : NULL, (int)bi, &dctx, (int)bi, 0) != 0 || local.len != raw_lens[bi]) { fail = 1; break; }
            memcpy(out + boff[bi], local.p, local.len);
        }
        buf_free(&local);
    } else {
        B2DecJob job = { &m, pays, lens, raw_lens, rec_bases, (int)nblocks, &ref, have_g ? &g : NULL, out, boff, 0, 0, &dctx };
        pthread_t th[16];
        for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, b2_dec_worker, &job);
        for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
        fail = job.fail;
    }
    g_gdedup = NULL; g_gdedup_n = 0;
    int rc = -1;
    if (!fail && have_g) {
        Buf *views = (Buf*)calloc((size_t)nblocks, sizeof(Buf));
        if (!views) fail = 1;
        else {
            for (uint32_t bi = 0; bi < nblocks; bi++) { views[bi].p = out + boff[bi]; views[bi].len = raw_lens[bi]; views[bi].cap = raw_lens[bi]; }
            if (apply_global_dedup(views, (int)nblocks, g.dedup_plan, g.n_dedup) != 0) fail = 1;
            free(views);
        }
    }
    if (!fail) {
        MmDeferBase *bases = (MmDeferBase*)calloc((size_t)nblocks, sizeof(MmDeferBase));
        if (!bases) fail = 1;
        else {
            for (uint32_t bi = 0; bi < nblocks; bi++) { bases[bi].raw = out + boff[bi]; bases[bi].len = raw_lens[bi]; bases[bi].rec_base = (uint32_t)rec_bases[bi]; }
            if (mm_apply_deferred(&dctx, bases, (int)nblocks) != 0) fail = 1;
            free(bases);
        }
    }
    mm_defer_ctx_free(&dctx);
    if (!fail) rc = (int64_t)total_raw;
    if (have_g) free_global(&g);
    free(pays); free(lens); free(raw_lens); free(rec_bases); free(boff); model_free(&m);
    return rc;
}
int64_t bamz2_model_len(void) { return (int64_t)sizeof(bamz2_model_v5_data); }
int64_t bamz2_model_copy(uint8_t *dst, size_t cap) {
    size_t n = sizeof(bamz2_model_v5_data);
    if (n > cap) return -1;
    memcpy(dst, bamz2_model_v5_data, n);
    return (int64_t)n;
}

// ---------- FFI wrappers ----------
int64_t bamz2_ffi_encode(const uint8_t *raw, size_t raw_len,
                         const uint8_t *ref_seq, size_t ref_seq_len,
                         const uint64_t *ref_off, const uint64_t *ref_len, uint32_t n_ref,
                         const uint16_t *ref_map, uint32_t n_map, uint64_t ref_hash,
                         const uint8_t *model_buf, size_t model_len, uint8_t **out_ptr) {
    Model m; if (!model_load(&m, model_buf, model_len)) return -1;
    RefData ref; memset(&ref, 0, sizeof(ref));
    ref.seq = (uint8_t*)ref_seq; ref.seq_len = ref_seq_len; ref.seq_off = (uint64_t*)ref_off; ref.seq_len_arr = (uint64_t*)ref_len;
    ref.n_ref = n_ref; ref.ref_map = (uint16_t*)ref_map; ref.n_map = n_map; ref.hash = ref_hash;
    Buf pay; buf_init(&pay, 1 << 16);
    int r = bamz2_encode_block(&m, raw, raw_len, &ref, &pay);
    model_free(&m);
    if (r != 0) { buf_free(&pay); return -1; }
    *out_ptr = pay.p;
    return (int64_t)pay.len;
}
int64_t bamz2_ffi_decode(const uint8_t *comp, size_t comp_len,
                         const uint8_t *ref_seq, size_t ref_seq_len,
                         const uint64_t *ref_off, const uint64_t *ref_len, uint32_t n_ref,
                         const uint16_t *ref_map, uint32_t n_map, uint64_t ref_hash,
                         const uint8_t *model_buf, size_t model_len, uint8_t **out_ptr) {
    Model m; if (!model_load(&m, model_buf, model_len)) return -1;
    RefData ref; memset(&ref, 0, sizeof(ref));
    ref.seq = (uint8_t*)ref_seq; ref.seq_len = ref_seq_len; ref.seq_off = (uint64_t*)ref_off; ref.seq_len_arr = (uint64_t*)ref_len;
    ref.n_ref = n_ref; ref.ref_map = (uint16_t*)ref_map; ref.n_map = n_map; ref.hash = ref_hash;
    Buf out; buf_init(&out, 1 << 16);
    int r = bamz2_decode_block(&m, comp, comp_len, &ref, &out);
    model_free(&m);
    if (r != 0) { buf_free(&out); return -1; }
    *out_ptr = out.p;
    return (int64_t)out.len;
}
void bamz2_ffi_free(uint8_t *p) { free(p); }

int64_t bamz2_block_encode(const uint8_t *raw, size_t raw_len,
                           const uint8_t *ref_seq, size_t ref_seq_len,
                           const uint64_t *ref_off, size_t n_ref,
                           const uint64_t *ref_len, size_t ref_len_len,
                           const uint16_t *ref_map, size_t n_map,
                           uint64_t ref_hash,
                           const uint8_t *model_buf, size_t model_len,
                           uint8_t *out, size_t out_cap) {
    (void)ref_len_len;
    Model m; if (!model_load(&m, model_buf, model_len)) return -1;
    RefData ref; memset(&ref, 0, sizeof(ref));
    ref.seq = (uint8_t*)ref_seq; ref.seq_len = ref_seq_len; ref.seq_off = (uint64_t*)ref_off; ref.seq_len_arr = (uint64_t*)ref_len;
    ref.n_ref = (uint32_t)n_ref; ref.ref_map = (uint16_t*)ref_map; ref.n_map = (uint32_t)n_map; ref.hash = ref_hash;
    Buf pay; buf_init(&pay, 1 << 16);
    int r = bamz2_encode_block(&m, raw, raw_len, &ref, &pay);
    model_free(&m);
    if (r != 0) { buf_free(&pay); return -1; }
    if (pay.len > out_cap) { buf_free(&pay); return -2; }
    memcpy(out, pay.p, pay.len);
    int64_t n = (int64_t)pay.len; buf_free(&pay); return n;
}

int64_t bamz2_block_decode(const uint8_t *comp, size_t comp_len,
                           const uint8_t *ref_seq, size_t ref_seq_len,
                           const uint64_t *ref_off, size_t n_ref,
                           const uint64_t *ref_len, size_t ref_len_len,
                           const uint16_t *ref_map, size_t n_map,
                           uint64_t ref_hash,
                           const uint8_t *model_buf, size_t model_len,
                           uint8_t *out, size_t out_cap) {
    (void)ref_len_len;
    Model m; if (!model_load(&m, model_buf, model_len)) return -1;
    RefData ref; memset(&ref, 0, sizeof(ref));
    ref.seq = (uint8_t*)ref_seq; ref.seq_len = ref_seq_len; ref.seq_off = (uint64_t*)ref_off; ref.seq_len_arr = (uint64_t*)ref_len;
    ref.n_ref = (uint32_t)n_ref; ref.ref_map = (uint16_t*)ref_map; ref.n_map = (uint32_t)n_map; ref.hash = ref_hash;
    Buf o; buf_init(&o, 1 << 16);
    int r = bamz2_decode_block(&m, comp, comp_len, &ref, &o);
    model_free(&m);
    if (r != 0) { buf_free(&o); return -1; }
    if (o.len > out_cap) { buf_free(&o); return -2; }
    memcpy(out, o.p, o.len);
    int64_t n = (int64_t)o.len; buf_free(&o); return n;
}

// ---------- single-block decode with global AUX + cross-block dedup ----------
static int b2_find_primary_block(const uint32_t *rec_bases, uint32_t nblocks, uint32_t prim, uint32_t *out_bi) {
    for (uint32_t bi = 0; bi < nblocks; bi++) {
        if (prim >= rec_bases[bi] && prim < rec_bases[bi + 1]) { *out_bi = bi; return 0; }
    }
    return -1;
}

static int mm6_collect_deps(const uint8_t *ms, size_t mlen, const uint32_t *rec_bases, uint32_t nblocks,
                            uint32_t target_bi, uint32_t from_bi,
                            uint32_t *out_blocks, int *count, size_t out_cap) {
    if (!ms || mlen < 4 || ms[0] != 'M' || ms[1] != 'M' || ms[2] != '6' || ms[3] != 1) return 0;
    if (mlen < 18) return -1;
    size_t pos = 4;
    int nh = (int)rd_u16(ms, pos); pos += 2;
    if (nh > 255) return -1;
    for (int i = 0; i < nh; i++) {
        if (pos + 1 > mlen) return -1;
        int l = ms[pos++];
        if (l < 1 || l > 15 || pos + (size_t)l > mlen) return -1;
        pos += (size_t)l;
    }
    if (pos + 12 > mlen) return -1;
    uint32_t nt = rd_u32(ms, pos); pos += 4;
    uint32_t ml = rd_u32(ms, pos); pos += 4;
    if (pos + (size_t)ml + 4 > mlen) return -1;
    const uint8_t *meta = ms + pos; pos += ml;
    uint32_t xl = rd_u32(ms, pos); pos += 4;
    if (pos + (size_t)xl != mlen) return -1;
    Cur mc = { meta, ml, 0 };
    for (uint32_t t = 0; t < nt; t++) {
        if (mc.pos >= mc.len) return -1;
        uint8_t mk = meta[mc.pos++];
        if (mk == 1) continue;
        if (mk != 0 && mk != 2) return -1;
        if (mc.pos >= mc.len) return -1;
        int np = meta[mc.pos++];
        if (np < 1 || np > MM6_MAX_PARTS || mc.pos + (size_t)np > mc.len) return -1;
        mc.pos += (size_t)np;
        if (mk == 2) {
            uint64_t v = 0, pg = 0; int ok = 1;
            if (!cur_varint_chk(&mc, &v) || v > (1u << 20)) ok = 0;
            for (int pi = 0; ok && pi < np; pi++) if (!cur_varint_chk(&mc, &v) || v > (1u << 20)) ok = 0;
            if (ok && (!cur_varint_chk(&mc, &pg) || pg > 0xFFFFFFFFULL)) ok = 0;
            if (!ok) return -1;
            uint32_t pb = 0;
            if (b2_find_primary_block(rec_bases, nblocks, (uint32_t)pg, &pb) != 0) return -1;
            if (pb != target_bi && pb != from_bi) {
                int seen = 0;
                for (int k = 0; k < *count; k++) if (out_blocks[k] == pb) { seen = 1; break; }
                if (!seen) {
                    if ((size_t)(*count) >= out_cap) return -2;
                    out_blocks[(*count)++] = pb;
                }
            }
        }
    }
    return 0;
}

int64_t bamz2_block_primaries(const uint8_t *comp0, size_t comp0_len,
                              uint32_t target_bi, uint32_t nblocks,
                              const uint32_t *rec_bases, size_t rec_bases_len,
                              uint32_t *out_blocks, size_t out_cap) {
    if (!comp0 || !rec_bases || rec_bases_len < (size_t)nblocks + 1 || target_bi >= nblocks) return -1;
    const uint8_t *gs; size_t gs_len;
    if (extract_global(comp0, comp0_len, &gs, &gs_len) != 0) return -1;
    BamzGlobal g;
    if (parse_global(gs, gs_len, nblocks, &g) != 0) { free_global(&g); return -1; }
    int count = 0;
    uint32_t rb = rec_bases[target_bi], re = rec_bases[target_bi + 1];
    if (g.aux_ptr[0] && g.aux_len[0] && target_bi < g.nblocks) {
        int r = mm6_collect_deps(g.aux_ptr[0][target_bi], g.aux_len[0][target_bi], rec_bases, nblocks, target_bi, target_bi, out_blocks, &count, out_cap);
        if (r != 0) { free_global(&g); return r; }
    }
    for (int j = 0; j < g.n_dedup; j++) {
        uint32_t gr = g.dedup_plan[j].rec, gp = g.dedup_plan[j].prim;
        if (gr < rb || gr >= re) continue;
        if (gp >= rb && gp < re) continue;
        uint32_t pb = 0;
        if (b2_find_primary_block(rec_bases, nblocks, gp, &pb) != 0) { free_global(&g); return -1; }
        if (pb == target_bi) continue;
        int seen = 0;
        for (int k = 0; k < count; k++) if (out_blocks[k] == pb) { seen = 1; break; }
        if (!seen) {
            if ((size_t)count >= out_cap) { free_global(&g); return -2; }
            out_blocks[count++] = pb;
        }
    }
    for (int qi = 0; qi < count; qi++) {
        uint32_t bi = out_blocks[qi];
        if (g.aux_ptr[0] && g.aux_len[0] && bi < g.nblocks) {
            int r = mm6_collect_deps(g.aux_ptr[0][bi], g.aux_len[0][bi], rec_bases, nblocks, target_bi, bi, out_blocks, &count, out_cap);
            if (r != 0) { free_global(&g); return r; }
        }
    }
    free_global(&g);
    return count;
}

int64_t bamz2_block_qual_blocks(const uint8_t *comp0, size_t comp0_len,
                                uint32_t target_bi, uint32_t nblocks,
                                const uint32_t *rec_bases, size_t rec_bases_len) {
    if (!comp0 || !rec_bases || rec_bases_len < (size_t)nblocks + 1 || target_bi >= nblocks) return -1;
    const uint8_t *gs; size_t gs_len;
    if (extract_global(comp0, comp0_len, &gs, &gs_len) != 0) return -1;
    BamzGlobal g;
    if (parse_global(gs, gs_len, nblocks, &g) != 0) { free_global(&g); return -1; }
    uint8_t *need = (uint8_t*)calloc((size_t)nblocks, 1);
    if (!need) { free_global(&g); return -1; }
    need[target_bi] = 1;
    int64_t count = 1;
    uint32_t rb = rec_bases[target_bi], re = rec_bases[target_bi + 1];
    for (int j = 0; j < g.n_dedup; j++) {
        uint32_t gr = g.dedup_plan[j].rec, gp = g.dedup_plan[j].prim;
        if (gr < rb || gr >= re) continue;
        if (gp >= rb && gp < re) continue;
        if (!(g.dedup_plan[j].flags & 2)) continue;
        uint32_t pb = 0;
        if (b2_find_primary_block(rec_bases, nblocks, gp, &pb) != 0) { free(need); free_global(&g); return -1; }
        if (!need[pb]) { need[pb] = 1; count++; }
    }
    free(need);
    free_global(&g);
    return count;
}

typedef struct {
    const Model *m;
    const BamzGlobal *g;
    const RefData *ref;
    const uint8_t *pay; size_t pay_len;
    uint32_t bi; int rec_base;
    int skip_qual;
    int team_size;
    const DedupEnt *gdedup; int n_gdedup;
    Buf *out;
    MmDeferCtx *ctx;
    int fail;
} B2SingleJob;

static void b2_single_run(B2SingleJob *j) {
    Buf full; buf_init(&full, 1 << 16);
    if (!full.p) { j->fail = 1; return; }
    if (inject_aux_global(j->pay, j->pay_len, j->g, (int)j->bi, &full) != 0) { j->fail = 1; buf_free(&full); return; }
    if (decode_block_core_ex(j->m, full.p, full.len, j->ref, j->out, j->rec_base, j->ctx, 0, j->gdedup, j->n_gdedup, j->skip_qual, j->team_size) != 0) j->fail = 1;
    buf_free(&full);
}

static void *b2_single_leader(void *arg) {
    b2_single_run((B2SingleJob*)arg);
    return NULL;
}

typedef struct { B2SingleJob *jobs; int *order; int n; volatile int next; } B2SinglePool;
static void *b2_single_pool_worker(void *arg) {
    B2SinglePool *p = (B2SinglePool*)arg;
    for (;;) {
        int idx = __sync_fetch_and_add(&p->next, 1);
        if (idx >= p->n) break;
        b2_single_run(&p->jobs[p->order[idx]]);
    }
    return NULL;
}

int64_t bamz2_block_decode_global(const uint8_t *comp0, size_t comp0_len,
                                  const uint8_t *comp_target, size_t comp_target_len,
                                  uint32_t target_bi, uint32_t nblocks,
                                  const uint32_t *rec_bases, size_t rec_bases_len,
                                  const uint32_t *prim_bi, size_t prim_bi_len,
                                  const uint64_t *prim_off, size_t prim_off_len,
                                  const uint64_t *prim_len, size_t prim_len_len,
                                  const uint8_t *prim_buf, size_t prim_buf_len,
                                  int32_t n_prim,
                                  const uint8_t *ref_seq, size_t ref_seq_len,
                                  const uint64_t *ref_off, size_t n_ref,
                                  const uint64_t *ref_len, size_t ref_len_len,
                                  const uint16_t *ref_map, size_t n_map,
                                  uint64_t ref_hash,
                                  const uint8_t *model_buf, size_t model_len,
                                  int nthreads,
                                  uint8_t *out, size_t out_cap) {
    (void)prim_bi_len; (void)prim_off_len; (void)prim_len_len; (void)prim_buf_len; (void)ref_len_len;
    if (!comp0 || !comp_target || !rec_bases || rec_bases_len < (size_t)nblocks + 1 || target_bi >= nblocks) return -1;
    if (n_prim < 0 || (n_prim > 0 && (!prim_bi || !prim_off || !prim_len || !prim_buf))) return -1;
    if (nblocks == 0) return -1;
    Model m; if (!model_load(&m, model_buf, model_len)) return -1;
    RefData ref; memset(&ref, 0, sizeof(ref));
    ref.seq = (uint8_t*)ref_seq; ref.seq_len = ref_seq_len; ref.seq_off = (uint64_t*)ref_off; ref.seq_len_arr = (uint64_t*)ref_len;
    ref.n_ref = (uint32_t)n_ref; ref.ref_map = (uint16_t*)ref_map; ref.n_map = (uint32_t)n_map; ref.hash = ref_hash;
    const uint8_t *gs; size_t gs_len;
    BamzGlobal g; memset(&g, 0, sizeof(g));
    if (extract_global(comp0, comp0_len, &gs, &gs_len) != 0 || parse_global(gs, gs_len, nblocks, &g) != 0) { free_global(&g); model_free(&m); return -1; }
    Model vm; int v4_loaded = 0; const Model *wm = &m;
    if (comp_target_len >= 5 && memcmp(comp_target, "BAMZ", 4) == 0 && comp_target[4] == BAMZ2_VER_V4) {
        if (!model_load(&vm, bamz2_model_v4_data, sizeof(bamz2_model_v4_data))) { free_global(&g); model_free(&m); return -1; }
        v4_loaded = 1; wm = &vm;
    }
    int np = n_prim > 0 ? (int)n_prim : 0;
    int nb = 1 + np;
    int rc = -1;
    Buf *outs = (Buf*)calloc((size_t)nb, sizeof(Buf));
    B2SingleJob *jobs = (B2SingleJob*)calloc((size_t)nb, sizeof(B2SingleJob));
    int *order = (int*)calloc((size_t)nb, sizeof(int));
    MmDeferCtx *ctxs = (MmDeferCtx*)calloc((size_t)nb, sizeof(MmDeferCtx));
    MmDeferCtx allctx; memset(&allctx, 0, sizeof(allctx));
    uint8_t *need_qual = (uint8_t*)calloc((size_t)nb, 1);
    Rec **precs = NULL; uint32_t **pcigs = NULL; int *pdone = NULL; int *pnrecs = NULL;
    Rec *trecs = NULL; uint32_t *tcigs = NULL;
    int fail = 0;
    if (!outs || !jobs || !order || !ctxs || !need_qual) fail = 1;
    for (int s = 0; !fail && s < nb; s++) {
        mm_defer_ctx_init(&ctxs[s], 1);
        if (!ctxs[s].lists) fail = 1;
    }
    need_qual[0] = 1;
    if (!fail) {
        for (int k = 0; k < np; k++) {
            if (prim_bi[k] >= nblocks) { fail = 1; break; }
            if (prim_off[k] > (uint64_t)prim_buf_len || prim_len[k] > (uint64_t)prim_buf_len - prim_off[k]) { fail = 1; break; }
        }
    }
    uint32_t rb = rec_bases[target_bi], re = rec_bases[target_bi + 1];
    if (!fail) {
        for (int j = 0; j < g.n_dedup; j++) {
            uint32_t gr = g.dedup_plan[j].rec, gp = g.dedup_plan[j].prim;
            if (gr < rb || gr >= re) continue;
            if (gp >= rb && gp < re) continue;
            int pi = -1;
            for (int k = 0; k < np; k++) {
                uint32_t pb = prim_bi[k];
                if (gp >= rec_bases[pb] && gp < rec_bases[pb + 1]) { pi = k; break; }
            }
            if (pi < 0) { fail = 1; break; }
            if (g.dedup_plan[j].flags & 2) need_qual[pi + 1] = 1;
        }
    }
    if (!fail) {
        for (int s = 0; s < nb; s++) {
            B2SingleJob *j = &jobs[s];
            j->m = wm; j->g = &g; j->ref = &ref;
            if (s == 0) {
                j->pay = comp_target; j->pay_len = comp_target_len; j->bi = target_bi; j->skip_qual = 0;
            } else {
                int k = s - 1;
                j->pay = prim_buf + prim_off[k]; j->pay_len = (size_t)prim_len[k]; j->bi = prim_bi[k]; j->skip_qual = need_qual[s] ? 0 : 1;
            }
            j->rec_base = (int)rec_bases[j->bi];
            j->gdedup = g.dedup_plan; j->n_gdedup = g.n_dedup;
            j->out = &outs[s]; j->ctx = &ctxs[s]; j->fail = 0;
        }
        int oi = 0;
        order[oi++] = 0;
        for (int s = 1; s < nb; s++) if (!jobs[s].skip_qual) order[oi++] = s;
        for (int s = 1; s < nb; s++) if (jobs[s].skip_qual) order[oi++] = s;
        for (int s = 0; s < nb; s++) jobs[s].team_size = 1;
        uint64_t total_pay = comp_target_len;
        for (int k = 0; k < np; k++) total_pay += prim_len[k];
#ifdef __ARM_NEON
        int pc = b2_fast_cores();
#else
        int pc = nthreads < 1 ? (nb < 16 ? nb : 16) : nthreads;
#endif
        int C = nthreads < 1 ? pc : (nthreads < pc ? nthreads : pc);
        if (C < 1) C = 1;
        if (C > 16) C = 16;
        if (total_pay < (1u << 11)) C = 1;
        int qidx[16], sidx[16]; int nq = 0, ns = 0;
        for (int s = 0; s < nb; s++) { if (jobs[s].skip_qual) sidx[ns++] = s; else qidx[nq++] = s; }
        if (C <= 1) {
            for (int o = 0; o < nb; o++) b2_single_run(&jobs[order[o]]);
        } else {
            int done_q = 0;
            while (done_q < nq) {
                int rem = nq - done_q;
                int wave = rem, tq = 1;
                if (rem * 4 <= C) { tq = 4; }
                else if (rem * 2 <= C) { tq = 2; }
                else if (rem > C) { wave = C; }
                if (wave > rem) wave = rem;
                pthread_t qth[16];
                for (int w = 0; w < wave; w++) {
                    int s = qidx[done_q + w];
                    jobs[s].team_size = tq;
                    pthread_create(&qth[w], NULL, b2_single_leader, &jobs[s]);
                }
                for (int w = 0; w < wave; w++) pthread_join(qth[w], NULL);
                done_q += wave;
            }
            for (int k = 0; k < ns; k++) {
                int s = sidx[k];
                jobs[s].team_size = 1;
                b2_single_run(&jobs[s]);
            }
        }
        for (int s = 0; s < nb; s++) if (jobs[s].fail) fail = 1;
    }
    int ctx_moved = 0;
    if (!fail) {
        mm_defer_ctx_init(&allctx, nb);
        if (!allctx.lists) fail = 1;
        else {
            for (int s = 0; s < nb; s++) {
                allctx.lists[s] = ctxs[s].lists[0];
                ctxs[s].lists[0].e = NULL; ctxs[s].lists[0].n = 0; ctxs[s].lists[0].cap = 0;
            }
            ctx_moved = 1;
        }
    }
    int tnr = 0;
    if (!fail) {
        uint64_t hdr_len = b2_bam_header_len(outs[0].p, outs[0].len);
        uint32_t tncig = 0;
        tnr = b2_parse_records(outs[0].p, outs[0].len, hdr_len, &trecs, &tcigs, &tncig);
        if (tnr < 0) fail = 1;
    }
    precs = (Rec**)calloc((size_t)(np > 0 ? np : 1), sizeof(Rec*));
    pcigs = (uint32_t**)calloc((size_t)(np > 0 ? np : 1), sizeof(uint32_t*));
    pdone = (int*)calloc((size_t)(np > 0 ? np : 1), sizeof(int));
    pnrecs = (int*)calloc((size_t)(np > 0 ? np : 1), sizeof(int));
    if (!precs || !pcigs || !pdone || !pnrecs) fail = 1;
    for (int k = 0; !fail && k < np; k++) {
        uint64_t phdr = b2_bam_header_len(outs[k + 1].p, outs[k + 1].len);
        uint32_t pncig = 0;
        int pnr = b2_parse_records(outs[k + 1].p, outs[k + 1].len, phdr, &precs[k], &pcigs[k], &pncig);
        if (pnr < 0) { fail = 1; break; }
        pnrecs[k] = pnr; pdone[k] = 1;
    }
    if (!fail) {
        MmDeferBase *bases = (MmDeferBase*)calloc((size_t)nb, sizeof(MmDeferBase));
        if (!bases) fail = 1;
        else {
            bases[0].raw = outs[0].p; bases[0].len = outs[0].len; bases[0].rec_base = rec_bases[target_bi];
            for (int k = 0; k < np; k++) { bases[k + 1].raw = outs[k + 1].p; bases[k + 1].len = outs[k + 1].len; bases[k + 1].rec_base = rec_bases[prim_bi[k]]; }
            if (mm_apply_deferred(&allctx, bases, nb) != 0) fail = 1;
            free(bases);
        }
    }
    if (!fail) {
        uint8_t *tp = outs[0].p;
        for (int j = 0; j < g.n_dedup; j++) {
            uint32_t gr = g.dedup_plan[j].rec, gp = g.dedup_plan[j].prim, off = g.dedup_plan[j].off; uint8_t fl = g.dedup_plan[j].flags;
            if (gr < rb || gr >= re) continue;
            if (gr - rb >= (uint32_t)tnr) { fail = 1; break; }
            Rec *rr = &trecs[gr - rb];
            Rec *pr = NULL; uint8_t *praw = NULL;
            if (gp >= rb && gp < re) {
                if (gp - rb >= (uint32_t)tnr) { fail = 1; break; }
                pr = &trecs[gp - rb]; praw = tp;
            } else {
                int pi = -1;
                for (int k = 0; k < np; k++) {
                    uint32_t pb = prim_bi[k];
                    if (gp >= rec_bases[pb] && gp < rec_bases[pb + 1]) { pi = k; break; }
                }
                if (pi < 0) { fail = 1; break; }
                uint32_t pb = prim_bi[pi];
                uint32_t li = gp - rec_bases[pb];
                if (li >= (uint32_t)pnrecs[pi]) { fail = 1; break; }
                if ((fl & 2) && !need_qual[pi + 1]) { fail = 1; break; }
                pr = &precs[pi][li];
                praw = outs[pi + 1].p;
            }
            uint32_t Ls = rr->l_seq; int rcr = fl & 1;
            if (Ls == 0 || (uint64_t)off + Ls > pr->l_seq) { fail = 1; break; }
            for (uint32_t t = 0; t < Ls; t++) {
                uint32_t pt = rcr ? (off + Ls - 1 - t) : (off + t);
                uint8_t npb = (pt & 1) ? (praw[pr->seq_off + (pt >> 1)] & 15) : (praw[pr->seq_off + (pt >> 1)] >> 4);
                if (rcr) npb = b2_comp_nib(npb);
                uint8_t *dst = tp + rr->seq_off + (t >> 1);
                if (t & 1) *dst = (uint8_t)((*dst & 0xF0) | npb);
                else *dst = (uint8_t)((*dst & 0x0F) | (npb << 4));
            }
            if (fl & 2) {
                for (uint32_t t = 0; t < Ls; t++) {
                    uint32_t pt = rcr ? (off + Ls - 1 - t) : (off + t);
                    tp[rr->qual_off + t] = praw[pr->qual_off + pt];
                }
            }
        }
    }
    if (!fail) {
        if (outs[0].len > out_cap) rc = -2;
        else { memcpy(out, outs[0].p, outs[0].len); rc = (int64_t)outs[0].len; }
    }
    if (ctx_moved) mm_defer_ctx_free(&allctx);
    if (ctxs) {
        for (int s = 0; s < nb; s++) {
            if (ctxs[s].lists) { free(ctxs[s].lists[0].e); free(ctxs[s].lists); }
        }
        free(ctxs);
    }
    for (int k = 0; k < np; k++) { if (precs) free(precs[k]); if (pcigs) free(pcigs[k]); }
    free(precs); free(pcigs); free(pdone); free(pnrecs);
    free(trecs); free(tcigs);
    if (outs) { for (int s = 0; s < nb; s++) buf_free(&outs[s]); free(outs); }
    free(jobs); free(order); free(need_qual);
    free_global(&g);
    if (v4_loaded) model_free(&vm);
    model_free(&m);
    return rc;
}

#if defined(BAMZ2_CLI) && !defined(BAMZ2_LIB)
// ---------- CLI ----------
static uint8_t *cli_read_bam(const char *path, size_t *len) {
    gzFile f = gzopen(path, "rb"); if (!f) { fprintf(stderr, "cannot open %s\n", path); return NULL; }
    size_t cap = 1 << 28, n = 0; uint8_t *b = (uint8_t*)malloc(cap);
    for (;;) {
        if (n == cap) { cap *= 2; b = (uint8_t*)realloc(b, cap); }
        int r = gzread(f, b + n, (unsigned)(cap - n > (1u << 30) ? (1u << 30) : cap - n));
        if (r <= 0) break; n += r;
    }
    gzclose(f); *len = n; return b;
}
static int cli_build_ref(const uint8_t *bam, size_t bam_len, const char *fasta_path, RefData *ref, Fasta *fa) {
    memset(ref, 0, sizeof(*ref));
    if (!b2_load_fasta(fasta_path, fa)) return 0;
    ref->seq = fa->seq; ref->seq_len = fa->seq_len; ref->seq_off = fa->seq_off; ref->seq_len_arr = fa->seq_len_arr; ref->n_ref = fa->n;
    uint64_t h = b2_xxh64(fa->seq, fa->seq_len);
    for (uint32_t i = 0; i < fa->n; i++) h = b2_mix64(h ^ fa->seq_len_arr[i]);
    ref->hash = h;
    // parse BAM header ref names
    if (bam_len < 12 || memcmp(bam, "BAM\1", 4) != 0) return 0;
    uint32_t l_text = rd_u32(bam, 4); size_t off = 8 + l_text;
    if (off + 4 > bam_len) return 0;
    uint32_t n_ref = rd_u32(bam, off); off += 4;
    ref->ref_map = (uint16_t*)malloc(2 * (n_ref + 1)); ref->n_map = n_ref;
    for (uint32_t i = 0; i < n_ref; i++) {
        if (off + 4 > bam_len) return 0;
        uint32_t ln = rd_u32(bam, off); off += 4;
        if (off + ln + 4 > bam_len) return 0;
        char nm[256]; uint32_t cl = ln > 255 ? 255 : ln; memcpy(nm, bam + off, cl); nm[cl] = 0;
        off += ln + 4;
        ref->ref_map[i] = 0xFFFF;
        for (uint32_t j = 0; j < fa->n; j++) if (strcmp(nm, fa->names[j]) == 0) { ref->ref_map[i] = (uint16_t)j; break; }
    }
    return 1;
}
static uint8_t *cli_read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t*)malloc(n + 1); if (fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    fclose(f); *len = n; return b;
}
static double cli_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static int64_t g_last_raw = 0, g_last_comp = 0, g_last_blocks = 0, g_last_enc_ms = 0, g_last_dec_ms = 0;
int64_t bamz2_selftest(const char *bam_path, const char *ref_path, const char *model_path) {
    size_t bam_len = 0, model_len = 0;
    uint8_t *bam = cli_read_bam(bam_path, &bam_len); if (!bam) return -1;
    uint8_t *mbuf = cli_read_file(model_path, &model_len); if (!mbuf) { free(bam); return -1; }
    Fasta fa; RefData ref; if (!cli_build_ref(bam, bam_len, ref_path, &ref, &fa)) { free(bam); free(mbuf); return -1; }
    size_t bs = 32u << 20;
    size_t cap = bam_len + 4194304 + (bam_len / bs + 2) * 131072;
    uint8_t *cont = (uint8_t*)malloc(cap);
    if (!cont) { free(bam); free(mbuf); return -1; }
    double t0 = cli_now();
    int64_t clen = bamz2_container_encode(bam, bam_len, ref.seq, ref.seq_len, ref.seq_off, ref.n_ref, ref.seq_len_arr, ref.n_ref, ref.ref_map, ref.n_map, ref.hash, mbuf, model_len, (uint32_t)bs, 1, cont, cap);
    double t1 = cli_now();
    if (clen < 0) { free(bam); free(mbuf); free(cont); return -1; }
    uint8_t *out = (uint8_t*)malloc(bam_len + 16);
    if (!out) { free(bam); free(mbuf); free(cont); return -1; }
    int64_t olen = bamz2_container_decode(cont, (size_t)clen, ref.seq, ref.seq_len, ref.seq_off, ref.n_ref, ref.seq_len_arr, ref.n_ref, ref.ref_map, ref.n_map, ref.hash, mbuf, model_len, 1, out, bam_len + 16);
    double t2 = cli_now();
    int ok = (olen == (int64_t)bam_len && memcmp(out, bam, bam_len) == 0);
    g_last_raw = (int64_t)bam_len; g_last_comp = clen;
    g_last_blocks = clen >= 6 ? (int64_t)rd_u32(cont, 2) : 0;
    g_last_enc_ms = (int64_t)((t1 - t0) * 1000); g_last_dec_ms = (int64_t)((t2 - t1) * 1000);
    free(bam); free(mbuf); free(cont); free(out);
    return ok ? (int64_t)bam_len : -1;
}
int64_t bamz2_last_comp(void) { return g_last_comp; }
int64_t bamz2_last_blocks(void) { return g_last_blocks; }
int64_t bamz2_last_enc_ms(void) { return g_last_enc_ms; }
int64_t bamz2_last_dec_ms(void) { return g_last_dec_ms; }
#endif
