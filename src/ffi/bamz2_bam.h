// BAMZ v2 BAM parsing, ref handling, alignment arrays
#ifndef BAMZ2_BAM_H
#define BAMZ2_BAM_H
#include "bamz2_common.h"

typedef struct {
    int32_t ref_id, pos;
    uint8_t mapq;
    uint16_t bin, n_cig, flag;
    uint32_t l_seq;
    int32_t nref, npos, tlen;
    uint64_t name_off; uint32_t name_len;
    uint64_t cig_off;
    uint64_t seq_off, qual_off, aux_off, aux_len;
    uint64_t rec_off;
} Rec;

typedef struct {
    uint8_t *seq; uint64_t seq_len;
    uint64_t *seq_off, *seq_len_arr; uint32_t n_ref;
    uint8_t *names_blob; uint32_t *name_off; uint16_t *name_len; uint32_t n_names;
    uint16_t *ref_map; uint32_t n_map;
    uint64_t hash;
    void *clip_index;
} RefData;

static inline uint8_t b2_base_code(uint8_t c) {
    switch (c) { case 'A': case 'a': return 0; case 'C': case 'c': return 1; case 'G': case 'g': return 2; case 'T': case 't': return 3; default: return 4; }
}
static inline uint8_t b2_nib_code(uint8_t n) {
    static const uint8_t t[16] = {0,0,1,1,2,2,2,2,3,3,3,3,3,3,3,4};
    return t[n & 15];
}
static inline uint8_t b2_nib_base(uint8_t nib) {
    static const char *B = "=ACMGRSVTWYHKDBN";
    return (uint8_t)B[nib & 15];
}
static inline uint8_t b2_code_nib(uint8_t code) {
    static const uint8_t N[5] = {1, 2, 4, 8, 15};
    return N[code < 5 ? code : 4];
}
static inline uint8_t b2_ref_code(uint8_t b) {
    if (b == 'A') return 0; if (b == 'C') return 1; if (b == 'G') return 2; if (b == 'T') return 3; return 4;
}

// xxh64 (seed 0) matching ontzip.checksum.xxh64_default
static inline uint64_t b2_rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
static uint64_t b2_xxh64(const uint8_t *p, size_t len) {
    const uint64_t P1 = 0x9E3779B185EBCA87ULL, P2 = 0xC2B2AE3D27D4EB4FULL, P3 = 0x165667B19E3779F9ULL, P4 = 0x85EBCA77C2B2AE63ULL, P5 = 0x27D4EB2F165667C5ULL;
    const uint8_t *end = p + len; uint64_t h;
    if (len >= 32) {
        uint64_t v1 = P1 + P2, v2 = P2, v3 = 0, v4 = (uint64_t)0 - P1;
        const uint8_t *lim = end - 32;
        do {
            v1 = b2_rotl(v1 + rd_u64(p, 0) * P2, 31) * P1;
            v2 = b2_rotl(v2 + rd_u64(p, 8) * P2, 31) * P1;
            v3 = b2_rotl(v3 + rd_u64(p, 16) * P2, 31) * P1;
            v4 = b2_rotl(v4 + rd_u64(p, 24) * P2, 31) * P1;
            p += 32;
        } while (p <= lim);
        h = b2_rotl(v1, 1) + b2_rotl(v2, 7) + b2_rotl(v3, 12) + b2_rotl(v4, 18);
        uint64_t vs[4] = {v1, v2, v3, v4};
        for (int i = 0; i < 4; i++) { h = (h ^ (b2_rotl(vs[i] * P2, 31) * P1)) * P1 + P4; }
    } else h = P5;
    h += (uint64_t)len;
    while (p + 8 <= end) { h = (b2_rotl(h ^ (b2_rotl(rd_u64(p, 0) * P2, 31) * P1), 27) * P1) + P4; p += 8; }
    if (p + 4 <= end) { h = (b2_rotl(h ^ ((uint64_t)rd_u32(p, 0) * P1), 23) * P2) + P3; p += 4; }
    while (p < end) { h = b2_rotl(h ^ ((uint64_t)(*p) * P5), 11) * P1; p++; }
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
    return h;
}
static inline uint64_t b2_mix64(uint64_t x) {
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

// parse BAM header length (0 if not a header block)
static uint64_t b2_bam_header_len(const uint8_t *raw, size_t n) {
    if (n < 12 || memcmp(raw, "BAM\1", 4) != 0) return 0;
    uint32_t l_text = rd_u32(raw, 4);
    if ((uint64_t)l_text + 12 > n) return 0;
    size_t off = 8 + l_text;
    uint32_t n_ref = rd_u32(raw, off); off += 4;
    for (uint32_t i = 0; i < n_ref; i++) {
        if (off + 4 > n) return 0;
        uint32_t l_name = rd_u32(raw, off); off += 4;
        if (off + l_name + 4 > n) return 0;
        off += l_name + 4;
    }
    return off;
}

// parse records from raw block; returns count, fills recs/cigs
static int b2_parse_records(const uint8_t *raw, size_t n, uint64_t hdr_len, Rec **out_recs, uint32_t **out_cigs, uint32_t *out_ncig) {
    size_t capr = 1024, nc = 0, capc = 4096, ncg = 0;
    Rec *recs = (Rec*)malloc(sizeof(Rec) * capr);
    uint32_t *cigs = (uint32_t*)malloc(4 * capc);
    uint64_t pos = hdr_len;
    while (pos < n) {
        if (pos + 4 > n) { free(recs); free(cigs); return -1; }
        uint32_t bs = rd_u32(raw, pos); pos += 4;
        if (bs < 32 || pos + bs > n) { free(recs); free(cigs); return -1; }
        const uint8_t *rp = raw + pos;
        Rec r; memset(&r, 0, sizeof(r));
        r.ref_id = rd_i32(rp, 0); r.pos = rd_i32(rp, 4);
        uint8_t l_rn = rp[8]; r.mapq = rp[9];
        r.bin = (uint16_t)rd_u16(rp, 10); r.n_cig = (uint16_t)rd_u16(rp, 12); r.flag = (uint16_t)rd_u16(rp, 14);
        r.l_seq = rd_u32(rp, 16); r.nref = rd_i32(rp, 20); r.npos = rd_i32(rp, 24); r.tlen = rd_i32(rp, 28);
        if (l_rn < 1 || 32 + (uint64_t)l_rn + (uint64_t)r.n_cig * 4 + ((uint64_t)r.l_seq + 1) / 2 + r.l_seq > bs) { free(recs); free(cigs); return -1; }
        r.name_off = pos + 32; r.name_len = l_rn - 1;
        uint64_t q = pos + 32 + l_rn;
        r.cig_off = ncg;
        for (int j = 0; j < r.n_cig; j++) {
            if (ncg == capc) { capc *= 2; cigs = (uint32_t*)realloc(cigs, 4 * capc); }
            cigs[ncg++] = rd_u32(raw, q + (size_t)j * 4);
        }
        q += (size_t)r.n_cig * 4;
        r.seq_off = q; q += ((uint64_t)r.l_seq + 1) / 2;
        r.qual_off = q; q += r.l_seq;
        r.aux_off = q; r.aux_len = pos + bs - q; r.rec_off = pos - 4;
        if (nc == capr) { capr *= 2; recs = (Rec*)realloc(recs, sizeof(Rec) * capr); }
        recs[nc++] = r;
        pos += bs;
    }
    *out_recs = recs; *out_cigs = cigs; *out_ncig = (uint32_t)ncg;
    return (int)nc;
}

// compute per-read alignment arrays; buffers must be size >= L
static void b2_align_read(int L, const uint8_t *s, const uint32_t *cig, int n_cig, int32_t ref_id, int32_t pos,
                          const RefData *ref, uint8_t *refb, uint8_t *aligned, uint8_t *indel, uint8_t *clip, uint8_t *refhpv, uint8_t *match) {
    memset(aligned, 0, L); memset(refb, 4, L); memset(indel, 16, L); memset(clip, 15, L); memset(refhpv, 0, L);
    const uint8_t *rs = NULL; uint64_t rlen = 0;
    if (ref && ref_id >= 0 && (uint32_t)ref_id < ref->n_map) {
        uint16_t c = ref->ref_map[ref_id];
        if (c != 0xFFFF && c < ref->n_ref) { rs = ref->seq + ref->seq_off[c]; rlen = ref->seq_len_arr[c]; }
    }
    int sp = 0; int64_t rp = pos;
    for (int j = 0; j < n_cig; j++) {
        uint32_t c = cig[j]; int op = c & 15; int ln = c >> 4;
        if (op == 0 || op == 7 || op == 8) {
            if (rs && rp >= 0 && rp + ln <= (int64_t)rlen && sp + ln <= L) {
                for (int k = 0; k < ln; k++) { refb[sp+k] = b2_base_code(rs[rp+k]); aligned[sp+k] = 1; }
            }
            rp += ln; sp += ln;
        } else if (op == 1) {
            for (int k = 0; k < ln && sp + k < L; k++) indel[sp+k] = 0;
            sp += ln;
        } else if (op == 2 || op == 3) {
            if (op == 2 && sp < L) { if (indel[sp] > 0) indel[sp] = 0; if (sp > 0 && indel[sp-1] > 0) indel[sp-1] = 0; }
            rp += ln;
        } else if (op == 4) {
            for (int k = 0; k < ln && sp + k < L; k++) clip[sp+k] = 0;
            sp += ln;
        } else if (op == 5) {
            if (sp < L) { if (clip[sp] > 0) clip[sp] = 0; if (sp > 0 && clip[sp-1] > 0) clip[sp-1] = 0; }
        }
        if (sp >= L) break;
    }
    for (int t = 1; t < L; t++) if (indel[t] > indel[t-1] + 1) indel[t] = indel[t-1] + 1;
    for (int t = L-2; t >= 0; t--) if (indel[t] > indel[t+1] + 1) indel[t] = indel[t+1] + 1;
    for (int t = 0; t < L; t++) if (indel[t] > 16) indel[t] = 16;
    for (int t = 1; t < L; t++) if (clip[t] > clip[t-1] + 1) clip[t] = clip[t-1] + 1;
    for (int t = L-2; t >= 0; t--) if (clip[t] > clip[t+1] + 1) clip[t] = clip[t+1] + 1;
    for (int t = 0; t < L; t++) if (clip[t] > 15) clip[t] = 15;
    // ref homopolymer run length at aligned positions (computed on the fly from ref)
    if (rs) {
        // walk aligned segments again to fill refhpv
        int sp2 = 0; int64_t rp2 = pos;
        for (int j = 0; j < n_cig; j++) {
            uint32_t c = cig[j]; int op = c & 15; int ln = c >> 4;
            if (op == 0 || op == 7 || op == 8) {
                if (rp2 >= 0 && rp2 + ln <= (int64_t)rlen && sp2 + ln <= L) {
                    for (int k = 0; k < ln; k++) {
                        int64_t p = rp2 + k; uint8_t b = rs[p];
                        int a = 0; while (p - a - 1 >= 0 && rs[p - a - 1] == b && a < 14) a++;
                        int d = 0; while (p + d + 1 < (int64_t)rlen && rs[p + d + 1] == b && a + d + 1 < 14) d++;
                        int tot = a + d + 1; if (tot > 14) tot = 14;
                        refhpv[sp2 + k] = (uint8_t)tot;
                    }
                }
                rp2 += ln; sp2 += ln;
            } else if (op == 1 || op == 4) sp2 += ln;
            else if (op == 2 || op == 3) rp2 += ln;
            if (sp2 >= L) break;
        }
    }
    for (int t = 0; t < L; t++) {
        if (aligned[t] && refb[t] < 4) match[t] = (s[t] == refb[t]) ? 0 : 1; else match[t] = 2;
    }
}

// FASTA parsing for CLI (returns RefData with names/seqs; ref_map built separately)
typedef struct { char **names; uint32_t n; uint8_t *seq; uint64_t seq_len; uint64_t *seq_off, *seq_len_arr; } Fasta;
static int b2_load_fasta(const char *path, Fasta *f) {
    FILE *fp = fopen(path, "rb"); if (!fp) return 0;
    fseek(fp, 0, SEEK_END); size_t n = ftell(fp); fseek(fp, 0, SEEK_SET);
    uint8_t *buf = (uint8_t*)malloc(n + 1); if (fread(buf, 1, n, fp) != n) { fclose(fp); free(buf); return 0; } fclose(fp);
    int nh = 0; for (size_t i = 0; i < n; i++) if (buf[i] == '>' && (i == 0 || buf[i-1] == '\n')) nh++;
    f->names = (char**)malloc(sizeof(char*) * (nh + 1)); f->seq_off = (uint64_t*)malloc(8 * (nh + 1)); f->seq_len_arr = (uint64_t*)malloc(8 * (nh + 1));
    f->seq = (uint8_t*)malloc(n + 1); f->seq_len = 0; f->n = 0;
    size_t i = 0;
    while (i < n) {
        if (buf[i] == '>') {
            size_t j = i + 1; while (j < n && buf[j] != '\n' && buf[j] != ' ' && buf[j] != '\r') j++;
            char *nm = (char*)malloc(j - i); memcpy(nm, buf + i + 1, j - i - 1); nm[j-i-1] = 0;
            f->names[f->n] = nm; f->seq_off[f->n] = f->seq_len;
            size_t s = j; while (s < n && buf[s] != '\n') s++; s++;
            size_t e = s; while (e < n && buf[e] != '>') e++;
            size_t ee = e; while (ee > s && (buf[ee-1] == '\n' || buf[ee-1] == '\r')) ee--;
            for (size_t k = s; k < ee; k++) { uint8_t c = buf[k]; if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue; if (c >= 'a' && c <= 'z') c -= 32; f->seq[f->seq_len++] = c; }
            f->seq_len_arr[f->n] = f->seq_len - f->seq_off[f->n];
            f->n++; i = e;
        } else i++;
    }
    free(buf); return 1;
}
#endif
