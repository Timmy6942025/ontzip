// BAM quality feature extractor for learned model training (W3-B1)
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <zlib.h>

static uint8_t *bam; static size_t bam_len;
static uint8_t *refbuf; static size_t ref_len;
static char **ref_names; static uint64_t *ref_off, *ref_l; static int n_ref;
static uint8_t *ref_hp; static uint64_t *ref_hp_off; static uint8_t *ref_hp_done;

typedef struct { int32_t ref_id, pos; uint8_t mapq; uint16_t flag, n_cig; uint32_t l_seq; uint32_t cig_off; uint64_t seq_off, qual_off; } Rec;
static Rec *recs; static int n_recs;
static uint32_t *cigs; static size_t n_cigs;

static inline uint32_t rd_u32(const uint8_t *d, size_t at) { return d[at] | (d[at+1]<<8) | (d[at+2]<<16) | ((uint32_t)d[at+3]<<24); }
static inline uint16_t rd_u16(const uint8_t *d, size_t at) { return d[at] | (d[at+1]<<8); }
static inline int32_t rd_i32(const uint8_t *d, size_t at) { return (int32_t)rd_u32(d, at); }

static void load_bam(const char *path) {
    gzFile f = gzopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(1); }
    size_t cap = 1<<28, n = 0; bam = malloc(cap);
    for (;;) {
        if (n == cap) { cap *= 2; bam = realloc(bam, cap); }
        int r = gzread(f, bam + n, (unsigned)(cap - n > (1<<30) ? (1<<30) : cap - n));
        if (r <= 0) break;
        n += r;
    }
    gzclose(f); bam_len = n;
    if (memcmp(bam, "BAM\1", 4) != 0) { fprintf(stderr, "not bam\n"); exit(1); }
    size_t off = 8 + rd_u32(bam, 4);
    n_ref = rd_u32(bam, off); off += 4;
    ref_names = malloc(sizeof(char*) * (n_ref + 1)); ref_l = malloc(8 * (n_ref + 1));
    for (int i = 0; i < n_ref; i++) {
        uint32_t ln = rd_u32(bam, off); off += 4;
        ref_names[i] = malloc(ln + 1); memcpy(ref_names[i], bam + off, ln); ref_names[i][ln] = 0; off += ln;
        ref_l[i] = rd_u32(bam, off); off += 4;
    }
    // records
    size_t capr = 65536; recs = malloc(sizeof(Rec) * capr); n_recs = 0;
    size_t capc = 1<<20; cigs = malloc(4 * capc); n_cigs = 0;
    while (off < bam_len) {
        uint32_t bs = rd_u32(bam, off); off += 4;
        size_t p = off;
        Rec r;
        r.ref_id = rd_i32(bam, p); r.pos = rd_i32(bam, p+4);
        uint8_t l_rn = bam[p+8]; r.mapq = bam[p+9];
        r.n_cig = rd_u16(bam, p+12); r.flag = rd_u16(bam, p+14); r.l_seq = rd_u32(bam, p+16);
        size_t q = p + 32 + l_rn;
        r.cig_off = (uint32_t)n_cigs;
        for (int j = 0; j < r.n_cig; j++) {
            if (n_cigs == capc) { capc *= 2; cigs = realloc(cigs, 4 * capc); }
            cigs[n_cigs++] = rd_u32(bam, q + j*4);
        }
        q += (size_t)r.n_cig * 4;
        r.seq_off = q; q += (r.l_seq + 1) / 2;
        r.qual_off = q;
        if (n_recs == (int)capr) { capr *= 2; recs = realloc(recs, sizeof(Rec) * capr); }
        recs[n_recs++] = r;
        off += bs;
    }
    fprintf(stderr, "bam raw %zu recs %d refs %d\n", bam_len, n_recs, n_ref);
}

static void load_ref(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { fprintf(stderr, "cannot open ref %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *raw = malloc(n + 1); fread(raw, 1, n, f); fclose(f);
    int nh = 0;
    for (size_t i = 0; i < n; i++) if (raw[i] == '>' && (i == 0 || raw[i-1] == '\n')) nh++;
    ref_names = realloc(ref_names, sizeof(char*) * (n_ref + nh + 1));
    ref_off = malloc(8 * (n_ref + nh + 1)); ref_l = realloc(ref_l, 8 * (n_ref + nh + 1));
    uint8_t *comp = malloc(n + 1); size_t clen = 0;
    int k = 0; size_t i = 0;
    while (i < n) {
        if (raw[i] == '>') {
            size_t j = i + 1; while (j < n && raw[j] != '\n' && raw[j] != ' ' && raw[j] != '\r') j++;
            char *nm = malloc(j - i); memcpy(nm, raw + i + 1, j - i - 1); nm[j-i-1] = 0;
            ref_names[n_ref + k] = nm;
            size_t s = j; while (s < n && raw[s] != '\n') s++; s++;
            size_t e = s; while (e < n && raw[e] != '>') e++;
            size_t off = clen;
            for (size_t p = s; p < e; p++) { uint8_t c = raw[p]; if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue; if (c >= 'a' && c <= 'z') c -= 32; comp[clen++] = c; }
            ref_off[n_ref + k] = off; ref_l[n_ref + k] = clen - off;
            k++; i = e;
        } else i++;
    }
    free(raw); refbuf = comp; ref_len = clen;
    fprintf(stderr, "ref fasta %zu contigs %d (compacted %zu bases)\n", n, k, clen);
    ref_hp = NULL; ref_hp_off = NULL; ref_hp_done = NULL;
}

static int find_ref(const char *nm) {
    for (int i = 0; i < n_ref; i++) if (strcmp(ref_names[i], nm) == 0) return i;
    return -1;
}

static inline uint8_t base_code(uint8_t c) {
    switch (c) { case 'A': case 'a': return 0; case 'C': case 'c': return 1; case 'G': case 'g': return 2; case 'T': case 't': return 3; default: return 4; }
}
static inline uint8_t nib_code(uint8_t n) {
    static const uint8_t t[16] = {0,0,1,1,2,2,2,2,3,3,3,3,3,3,3,4};
    return t[n & 15];
}

// feature list
typedef struct { const char *name; int card, dim, u16; } FDef;
static FDef FDEFS[] = {
    // quality history
    {"q1",128,8,0},{"q2",128,8,0},{"q3",128,8,0},{"q4",128,8,0},{"q5",128,4,0},{"q6",128,4,0},{"q7",128,4,0},{"q8",128,4,0},
    {"d1",17,4,0},{"d2",17,4,0},{"d3",17,4,0},
    {"m2",45,4,0},{"m4",45,4,0},{"m8",45,4,0},{"m16",45,4,0},{"m32",45,4,0},{"m64",45,4,0},{"m128",45,4,0},{"m256",45,4,0},
    {"s8",16,4,0},{"s32",16,4,0},{"rm",45,4,0},
    {"min8",128,4,0},{"max8",128,4,0},{"min16",128,4,0},{"max16",128,4,0},{"min32",128,4,0},{"max32",128,4,0},
    {"vol8",16,4,0},{"vol16",16,4,0},
    {"c90_16",16,4,0},{"c90_64",16,4,0},{"d90",16,4,0},
    {"c50_16",16,4,0},{"c50_64",16,4,0},{"d50",16,4,0},
    {"tr0",17,4,0},{"tr1",17,4,0},{"tr2",17,4,0},{"tr3",17,4,0},{"tr4",17,4,0},
    {"qrun",10,4,0},{"ema8",45,4,0},{"ema32",45,4,0},{"ema128",45,4,0},{"rstd",16,4,0},{"f64",45,4,0},
    {"med8",128,4,0},{"med16",128,4,0},{"m512",45,4,0},{"m1024",45,4,0},
    {"rmin",128,4,0},{"rmax",128,4,0},{"ddip",16,4,0},{"clow",16,4,0},{"chigh",16,4,0},
    // sequence
    {"base",5,4,0},{"sp1",5,4,0},{"sn1",5,4,0},{"sp2",5,4,0},{"sn2",5,4,0},{"sp3",5,4,0},{"sn3",5,4,0},
    {"sp4",5,4,0},{"sn4",5,4,0},{"sp5",5,4,0},{"sn5",5,4,0},{"sp6",5,4,0},{"sn6",5,4,0},{"sp7",5,4,0},{"sn7",5,4,0},
    {"hp",10,4,0},{"hpn",10,4,0},{"hpl",14,4,0},{"hpnl",14,4,0},{"hp_prev",10,4,0},{"hp_prev2",10,4,0},
    {"k3",65,8,0},{"k5",1025,8,1},{"k7",4097,8,1},{"k9",16385,8,1},{"k11",16385,4,1},{"k13",16385,4,1},
    {"gc4",5,4,0},{"gc8",9,4,0},{"gc16",17,4,0},{"gc32",33,4,0},
    {"k5a",45,4,0},{"k7a",45,4,0},{"k5g",45,4,0},{"k7g",45,4,0},{"k3a",45,4,0},{"bha",45,4,0},
    // position/read
    {"posb",41,4,0},{"endb",41,4,0},{"posb2",41,4,0},{"endb2",41,4,0},{"relb",10,4,0},{"lenb",21,4,0},{"lenb2",32,4,0},
    {"flagb",8,4,0},{"mapqb",4,4,0},{"rmean",91,4,0},{"rstd_all",16,4,0},
    // alignment
    {"match",3,4,0},{"mm_prev",3,4,0},{"mm_next",3,4,0},{"indel",17,4,0},{"refhp",15,4,0},{"refbase",5,4,0},{"clip",16,4,0},
    // ---- v4 candidate features ----
    {"q9",128,4,0},{"q10",128,4,0},{"q11",128,4,0},{"q12",128,4,0},{"q13",128,4,0},{"q14",128,4,0},{"q15",128,4,0},{"q16",128,4,0},
    {"d4",17,4,0},{"d5",17,4,0},{"d6",17,4,0},{"d7",17,4,0},
    {"qcnt16_0",17,4,0},{"qcnt16_1",17,4,0},{"qcnt16_2",17,4,0},{"qcnt16_3",17,4,0},{"qcnt16_4",17,4,0},{"qcnt16_5",17,4,0},{"qcnt16_6",17,4,0},{"qcnt16_7",17,4,0},
    {"qcnt64_0",65,4,0},{"qcnt64_1",65,4,0},{"qcnt64_2",65,4,0},{"qcnt64_3",65,4,0},{"qcnt64_4",65,4,0},{"qcnt64_5",65,4,0},{"qcnt64_6",65,4,0},{"qcnt64_7",65,4,0},
    {"q1dist",17,4,0},{"qrun16",17,4,0},
    {"hp_next",14,4,0},{"hp_prevbase",14,4,0},{"hp_max8",15,4,0},{"ndistinct8",5,4,0},
    {"refk3",65,4,0},{"refk5",1025,4,1},
    {"mm8",9,4,0},{"mm32",33,4,0},{"mmd",16,4,0},{"ind8",9,4,0},{"ind32",33,4,0},
    {"read_mm_rate",16,4,0},{"read_ind_rate",16,4,0},{"read_clip_frac",16,4,0},{"read_hp_frac",16,4,0},
    {"pos_abs",32,4,0},{"relpos2",32,4,0},{"posb3",85,4,0},{"endb3",85,4,0},{"lenb3",42,4,0},
    {"rfrac_low",16,4,0},{"rfrac_high",16,4,0},{"rfrac_90",16,4,0},{"rmean_first",45,4,0},{"rmean_last",45,4,0},{"rmed",45,4,0},
    {"q1_base",640,8,1},{"q1_hpl",1792,4,1},{"q1_match",384,4,1},{"q1_relb",1280,4,1},{"base_hpl",70,4,0},{"q1_rmean16",2048,4,1},
    {"rmean_prev",91,4,0},{"rstd_prev",16,4,0},
};
#define NFEAT ((int)(sizeof(FDEFS)/sizeof(FDEFS[0])))

static void **F; static int64_t Ntot; static uint8_t *Q; static int32_t *RID;

static inline int bucket_hp(int hp) {
    if (hp <= 8) return hp; if (hp <= 12) return 9; if (hp <= 20) return 10; if (hp <= 40) return 11; if (hp <= 80) return 12; return 13;
}
static inline int ilog2i(int v) { int r = 0; while (v > 1) { v >>= 1; r++; } return r; }

static void ensure_ref_hp(int rid) {
    if (rid < 0 || rid >= n_ref) return;
    if (ref_hp_done[rid]) return;
    int fi = find_ref(ref_names[rid]);
    if (fi < 0) { ref_hp_done[rid] = 1; return; }
    int idx = n_ref + fi;
    uint64_t L = ref_l[idx]; const uint8_t *rs = refbuf + ref_off[idx];
    uint8_t *hp = malloc(L ? L : 1);
    uint64_t i = 0;
    while (i < L) {
        uint64_t j = i + 1; uint8_t c = rs[i];
        while (j < L && rs[j] == c) j++;
        uint8_t v = (uint8_t)((j - i) > 14 ? 14 : (j - i));
        for (uint64_t k = i; k < j; k++) hp[k] = v;
        i = j;
    }
    ref_hp_off[rid] = (uint64_t)(uintptr_t)hp; // store pointer
    ref_hp_done[rid] = 1;
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: %s bam ref outdir stride [maxreads]\n", argv[0]); return 1; }
    const char *bampath = argv[1], *refpath = argv[2], *outdir = argv[3];
    int stride = atoi(argv[4]);
    int maxreads = argc > 5 ? atoi(argv[5]) : 1000000000;
    int pstride = argc > 6 ? atoi(argv[6]) : 1; if (pstride < 1) pstride = 1;
    const char *gmean_dir = argc > 7 ? argv[7] : NULL;
    load_bam(bampath);
    load_ref(refpath);
    ref_hp_done = calloc(n_ref, 1); ref_hp_off = calloc(n_ref, 8);
    // select reads
    int *sel = malloc(sizeof(int) * n_recs); int nsel = 0; int64_t tot = 0;
    for (int i = 0; i < n_recs && nsel < maxreads; i += stride) {
        if (recs[i].l_seq == 0) continue;
        sel[nsel++] = i; tot += (recs[i].l_seq + pstride - 1) / pstride;
    }
    Ntot = tot;
    fprintf(stderr, "selected %d reads, %lld positions\n", nsel, (long long)tot);
    F = malloc(sizeof(void*) * NFEAT);
    for (int f = 0; f < NFEAT; f++) {
        size_t sz = (size_t)tot * (FDEFS[f].u16 ? 2 : 1);
        F[f] = malloc(sz ? sz : 1);
    }
    Q = malloc(tot); RID = malloc(4 * tot);
    // global kmer means from train reads (read index % 5 != 0)
    static double gs5[1025], gs7[4097], gs3[65], gsbh[64*14];
    static int64_t gc5[1025], gc7[4097], gc3[65], gcbh[64*14];
    if (!gmean_dir) for (int si = 0; si < nsel; si++) {
        int ri = sel[si];
        if (ri % 5 == 0) continue;
        Rec r = recs[ri]; int L = r.l_seq;
        const uint8_t *sb = bam + r.seq_off; const uint8_t *qb = bam + r.qual_off;
        uint8_t *s = malloc(L);
        for (int t = 0; t < L; t++) { uint8_t n = (t & 1) ? (sb[t>>1] & 15) : (sb[t>>1] >> 4); s[t] = nib_code(n); }
        for (int t = 0; t < L; t++) {
            int b2 = t>=2?s[t-2]:4, b1 = t>=1?s[t-1]:4, c = s[t], n1 = t+1<L?s[t+1]:4, n2 = t+2<L?s[t+2]:4;
            int k5 = (b2<4&&b1<4&&n1<4&&n2<4) ? ((((b2*4+b1)*4+c)*4+n1)*4+n2) : 1024;
            int b3 = t>=3?s[t-3]:4, n3 = t+3<L?s[t+3]:4;
            int k7 = 4096;
            if (b3<4&&b2<4&&b1<4&&n1<4&&n2<4&&n3<4) {
                uint32_t code = ((((((uint32_t)b3*4+b2)*4+b1)*4+c)*4+n1)*4+n2)*4+n3;
                k7 = (int)(((uint64_t)code * 2654435761ULL) >> 16) & 4095;
            }
            int k3 = (b1<4&&n1<4) ? ((b1*4+c)*4+n1) : 64;
            int hp = 1; while (t - hp >= 0 && s[t-hp] == c) hp++;
            int hb = bucket_hp(hp); int bh = c*14 + hb;
            gs5[k5] += qb[t]; gc5[k5]++; gs7[k7] += qb[t]; gc7[k7]++; gs3[k3] += qb[t]; gc3[k3]++; gsbh[bh] += qb[t]; gcbh[bh]++;
        }
        free(s);
    }
    float gmean5[1025], gmean7[4097], gm3[65], gmbh[64*14];
    for (int i = 0; i < 1025; i++) gmean5[i] = gc5[i] ? (float)(gs5[i]/gc5[i]) : 30.0f;
    for (int i = 0; i < 4097; i++) gmean7[i] = gc7[i] ? (float)(gs7[i]/gc7[i]) : 30.0f;
    for (int i = 0; i < 65; i++) gm3[i] = gc3[i] ? (float)(gs3[i]/gc3[i]) : 30.0f;
    for (int i = 0; i < 64*14; i++) gmbh[i] = gcbh[i] ? (float)(gsbh[i]/gcbh[i]) : 30.0f;
    if (gmean_dir) {
        char gp[1024];
        snprintf(gp, sizeof(gp), "%s/gmean5.bin", gmean_dir); { FILE *o = fopen(gp, "rb"); if (!o || fread(gmean5, 4, 1025, o) != 1025) { fprintf(stderr, "bad gmean5\n"); return 1; } fclose(o); }
        snprintf(gp, sizeof(gp), "%s/gmean7.bin", gmean_dir); { FILE *o = fopen(gp, "rb"); if (!o || fread(gmean7, 4, 4097, o) != 4097) { fprintf(stderr, "bad gmean7\n"); return 1; } fclose(o); }
        snprintf(gp, sizeof(gp), "%s/gm3.bin", gmean_dir); { FILE *o = fopen(gp, "rb"); if (!o || fread(gm3, 4, 65, o) != 65) { fprintf(stderr, "bad gm3\n"); return 1; } fclose(o); }
        snprintf(gp, sizeof(gp), "%s/gmbh.bin", gmean_dir); { FILE *o = fopen(gp, "rb"); if (!o || fread(gmbh, 4, 64*14, o) != 64*14) { fprintf(stderr, "bad gmbh\n"); return 1; } fclose(o); }
    }
    // write gmeans
    char path[1024];
    snprintf(path, sizeof(path), "%s/gmean5.bin", outdir); { FILE *o = fopen(path, "wb"); fwrite(gmean5, 4, 1025, o); fclose(o); }
    snprintf(path, sizeof(path), "%s/gmean7.bin", outdir); { FILE *o = fopen(path, "wb"); fwrite(gmean7, 4, 4097, o); fclose(o); }
    snprintf(path, sizeof(path), "%s/gm3.bin", outdir); { FILE *o = fopen(path, "wb"); fwrite(gm3, 4, 65, o); fclose(o); }
    snprintf(path, sizeof(path), "%s/gmbh.bin", outdir); { FILE *o = fopen(path, "wb"); fwrite(gmbh, 4, 64*14, o); fclose(o); }

    int64_t g = 0;
    int prev_rmean_b = 45, prev_rstd_b = 8;
    // per-read scratch
    uint8_t *s = malloc(1<<20), *refb = malloc(1<<20), *aligned = malloc(1<<20), *indel = malloc(1<<20), *clip = malloc(1<<20), *refhpv = malloc(1<<20), *match = malloc(1<<20);
    int capL = 1<<20;
    for (int si = 0; si < nsel; si++) {
        int ri = sel[si];
        Rec r = recs[ri]; int L = r.l_seq;
        if (L > capL) { capL = L * 2; s = realloc(s, capL); refb = realloc(refb, capL); aligned = realloc(aligned, capL); indel = realloc(indel, capL); clip = realloc(clip, capL); refhpv = realloc(refhpv, capL); match = realloc(match, capL); }
        const uint8_t *sb = bam + r.seq_off; const uint8_t *qb = bam + r.qual_off;
        for (int t = 0; t < L; t++) { uint8_t n = (t & 1) ? (sb[t>>1] & 15) : (sb[t>>1] >> 4); s[t] = nib_code(n); }
        // alignment
        memset(aligned, 0, L); memset(refb, 4, L); memset(indel, 16, L); memset(clip, 15, L); memset(refhpv, 0, L);
        int fi = (r.ref_id >= 0 && r.ref_id < n_ref) ? find_ref(ref_names[r.ref_id]) : -1;
        const uint8_t *rs = NULL; uint64_t rlen = 0; uint8_t *rhp = NULL;
        if (fi >= 0) { int idx = n_ref + fi; rs = refbuf + ref_off[idx]; rlen = ref_l[idx]; ensure_ref_hp(r.ref_id); rhp = (uint8_t*)(uintptr_t)ref_hp_off[r.ref_id]; }
        int sp = 0; int64_t rp = r.pos;
        for (int j = 0; j < r.n_cig; j++) {
            uint32_t c = cigs[r.cig_off + j]; int op = c & 15; int ln = c >> 4;
            if (op == 0 || op == 7 || op == 8) {
                if (rs && rp >= 0 && rp + ln <= (int64_t)rlen && sp + ln <= L) {
                    for (int k = 0; k < ln; k++) {
                        refb[sp+k] = base_code(rs[rp+k]); aligned[sp+k] = 1;
                        refhpv[sp+k] = rhp ? rhp[rp+k] : 0;
                    }
                }
                rp += ln; sp += ln;
            } else if (op == 1) {
                for (int k = 0; k < ln && sp+k < L; k++) indel[sp+k] = 0;
                sp += ln;
            } else if (op == 2 || op == 3) {
                if (op == 2 && sp < L) { if (indel[sp] > 0) indel[sp] = 0; if (sp > 0 && indel[sp-1] > 0) indel[sp-1] = 0; }
                rp += ln;
            } else if (op == 4) {
                for (int k = 0; k < ln && sp+k < L; k++) clip[sp+k] = 0;
                sp += ln;
            } else if (op == 5) {
                if (sp < L) { if (clip[sp] > 0) clip[sp] = 0; if (sp > 0 && clip[sp-1] > 0) clip[sp-1] = 0; }
            }
            if (sp >= L) break;
        }
        // distance transforms for indel and clip (capped)
        for (int t = 1; t < L; t++) if (indel[t] > indel[t-1] + 1) indel[t] = indel[t-1] + 1;
        for (int t = L-2; t >= 0; t--) if (indel[t] > indel[t+1] + 1) indel[t] = indel[t+1] + 1;
        for (int t = 0; t < L; t++) if (indel[t] > 16) indel[t] = 16;
        for (int t = 1; t < L; t++) if (clip[t] > clip[t-1] + 1) clip[t] = clip[t-1] + 1;
        for (int t = L-2; t >= 0; t--) if (clip[t] > clip[t+1] + 1) clip[t] = clip[t+1] + 1;
        for (int t = 0; t < L; t++) if (clip[t] > 15) clip[t] = 15;
        for (int t = 0; t < L; t++) {
            if (aligned[t] && refb[t] < 4) match[t] = (s[t] == refb[t]) ? 0 : 1; else match[t] = 2;
        }
        // read-level stats
        double rsum_all = 0, rsq_all = 0;
        for (int t = 0; t < L; t++) { rsum_all += qb[t]; rsq_all += (double)qb[t]*qb[t]; }
        double rmean_d = rsum_all / L; double rvar = rsq_all / L - rmean_d*rmean_d; if (rvar < 0) rvar = 0;
        int rmean_b = (int)(rmean_d + 0.5); if (rmean_b > 90) rmean_b = 90;
        int rstd_b = (int)(sqrt(rvar) * 0.5); if (rstd_b > 15) rstd_b = 15;
        int fb0 = (r.flag == 0 || r.flag == 16) ? 0 : ((r.flag == 256 || r.flag == 272) ? 1 : ((r.flag == 2048 || r.flag == 2064) ? 2 : 3));
        int flagb = fb0 * 2 + ((r.flag & 16) ? 1 : 0);
        int mapqb = r.mapq >> 4; if (mapqb > 3) mapqb = 3;
        int lenb = ilog2i(L); if (lenb > 20) lenb = 20;
        int lenb2 = L >> 10; if (lenb2 > 31) lenb2 = 31;
        // quality state
        uint8_t qh[16]; for (int k = 0; k < 16; k++) qh[k] = 127;
        uint8_t qbuf[1024]; memset(qbuf, 0, sizeof(qbuf));
        uint8_t dhist[16]; memset(dhist, 0, sizeof(dhist));
        uint8_t c90h[64]; memset(c90h, 0, sizeof(c90h));
        uint8_t c50h[64]; memset(c50h, 0, sizeof(c50h));
        int qrun = 0, last90 = -1000000, last50 = -1000000, lastdip = -1000000;
        int64_t sum[8] = {0}; static const int Ks[8] = {2,4,8,16,32,64,128,256};
        int64_t sq8 = 0, sq32 = 0, rsum = 0, f64sum = 0; int f64cnt = 0;
        double e8 = 30.0, e32 = 30.0, e128 = 30.0, rsum_d = 0, rsq_d = 0;
        int rmn = 255, rmx = -1;
        static double as5[1025], as7[4097], as3[65], asbh[64*14];
        static int32_t ac5[1025], ac7[4097], ac3[65], acbh[64*14];
        memset(as5,0,sizeof(as5)); memset(ac5,0,sizeof(ac5)); memset(as7,0,sizeof(as7)); memset(ac7,0,sizeof(ac7));
        memset(as3,0,sizeof(as3)); memset(ac3,0,sizeof(ac3)); memset(asbh,0,sizeof(asbh)); memset(acbh,0,sizeof(acbh));
        int hp_run = 1, hp_prev = 0, hp_prev2 = 0;
        int qrun16 = 0;
        // v4 read-level precomputation
        int rfrac_low = 0, rfrac_high = 0, rfrac_90 = 0, rmean_first = 0, rmean_last = 0, rmed = 0;
        int read_mm_rate = 0, read_ind_rate = 0, read_clip_frac = 0, read_hp_frac = 0;
        {
            int cl = 0, ch = 0, c90 = 0;
            for (int t = 0; t < L; t++) { int q = qb[t]; if (q < 10) cl++; if (q > 40) ch++; if (q == 90) c90++; }
            rfrac_low = (int)((int64_t)cl * 16 / L); if (rfrac_low > 15) rfrac_low = 15;
            rfrac_high = (int)((int64_t)ch * 16 / L); if (rfrac_high > 15) rfrac_high = 15;
            rfrac_90 = (int)((int64_t)c90 * 16 / L); if (rfrac_90 > 15) rfrac_90 = 15;
            int n10 = L / 10; if (n10 < 1) n10 = 1;
            double s_first = 0, s_last = 0;
            for (int t = 0; t < n10; t++) s_first += qb[t];
            for (int t = L - n10; t < L; t++) s_last += qb[t];
            rmean_first = (int)((s_first / n10) * 0.5); if (rmean_first > 44) rmean_first = 44; if (rmean_first < 0) rmean_first = 0;
            rmean_last = (int)((s_last / n10) * 0.5); if (rmean_last > 44) rmean_last = 44; if (rmean_last < 0) rmean_last = 0;
            int hist[128]; memset(hist, 0, sizeof(hist));
            for (int t = 0; t < L; t++) hist[qb[t] & 127]++;
            int half = L / 2, acc = 0, med = 0;
            for (int k = 0; k < 128; k++) { acc += hist[k]; if (acc > half) { med = k; break; } }
            rmed = (int)(med * 0.5); if (rmed > 44) rmed = 44;
            int cm = 0, ci = 0, cc = 0, chp = 0;
            for (int t = 0; t < L; t++) { if (match[t] == 1) cm++; if (indel[t] == 0) ci++; if (clip[t] == 0) cc++; }
            { int run = 1; for (int t = 0; t < L; t++) { if (t > 0 && s[t] == s[t-1]) run++; else run = 1; if (run >= 3) chp++; } }
            read_mm_rate = (int)((int64_t)cm * 16 / L); if (read_mm_rate > 15) read_mm_rate = 15;
            read_ind_rate = (int)((int64_t)ci * 16 / L); if (read_ind_rate > 15) read_ind_rate = 15;
            read_clip_frac = (int)((int64_t)cc * 16 / L); if (read_clip_frac > 15) read_clip_frac = 15;
            read_hp_frac = (int)((int64_t)chp * 16 / L); if (read_hp_frac > 15) read_hp_frac = 15;
        }
        for (int t = 0; t < L; t++) {
            int q = qb[t];
            int base = s[t];
            int sp1 = t>=1?s[t-1]:4, sn1 = t+1<L?s[t+1]:4, sp2 = t>=2?s[t-2]:4, sn2 = t+2<L?s[t+2]:4;
            int sp3 = t>=3?s[t-3]:4, sn3 = t+3<L?s[t+3]:4;
            int k3 = (sp1<4&&sn1<4) ? ((sp1*4+base)*4+sn1) : 64;
            int k5 = (sp2<4&&sp1<4&&sn1<4&&sn2<4) ? ((((sp2*4+sp1)*4+base)*4+sn1)*4+sn2) : 1024;
            int k7 = 4096;
            if (sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4) {
                uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
                k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
            }
            if (t % pstride == 0) {
            int64_t gi = g + t / pstride;
            Q[gi] = (uint8_t)q; RID[gi] = si;
            // ---- quality features ----
            int f = 0;
            #define PUT8(v) do { ((uint8_t*)F[f])[gi] = (uint8_t)(v); f++; } while(0)
            #define PUT16(v) do { ((uint16_t*)F[f])[gi] = (uint16_t)(v); f++; } while(0)
            for (int k = 0; k < 8; k++) PUT8(qh[k]);
            int d1 = (int)qh[0] - (int)qh[1] + 8; if (d1<0) d1=0; if (d1>16) d1=16;
            int d2 = (int)qh[1] - (int)qh[2] + 8; if (d2<0) d2=0; if (d2>16) d2=16;
            int d3 = (int)qh[2] - (int)qh[3] + 8; if (d3<0) d3=0; if (d3>16) d3=16;
            PUT8(d1); PUT8(d2); PUT8(d3);
            double mf[8];
            for (int i = 0; i < 8; i++) {
                int K = Ks[i]; int cnt = t < K ? t : K; if (cnt < 1) cnt = 1;
                double mean = (double)sum[i] / cnt; mf[i] = mean;
                int b = (int)(mean * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
                PUT8(b);
            }
            {
                int cnt8 = t < 8 ? t : 8; if (cnt8 < 1) cnt8 = 1;
                double var8 = (double)sq8 / cnt8 - mf[2]*mf[2]; if (var8 < 0) var8 = 0;
                int b8 = (int)(sqrt(var8) * 0.5); if (b8 > 15) b8 = 15; PUT8(b8);
                int cnt32 = t < 32 ? t : 32; if (cnt32 < 1) cnt32 = 1;
                double var32 = (double)sq32 / cnt32 - mf[4]*mf[4]; if (var32 < 0) var32 = 0;
                int b32 = (int)(sqrt(var32) * 0.5); if (b32 > 15) b32 = 15; PUT8(b32);
            }
            { double rm = (t > 0) ? (double)rsum / t : 30.0; int b = (int)(rm * 0.5); if (b > 44) b = 44; if (b < 0) b = 0; PUT8(b); }
            {
                static const int MK[3] = {8,16,32};
                for (int mi = 0; mi < 3; mi++) {
                    int K = MK[mi]; int mn = 255, mx = -1;
                    for (int k = 1; k <= K; k++) { int v = (t >= k) ? qbuf[(t - k) & 1023] : 127; if (v < mn) mn = v; if (v > mx) mx = v; }
                    PUT8(mn); PUT8(mx);
                }
            }
            {
                int s8 = 0, s16 = 0;
                for (int k = 0; k < 16; k++) { int v = dhist[k]; s16 += v; if (k < 8) s8 += v; }
                int v8 = s8 / 8; if (v8 > 15) v8 = 15; int v16 = s16 / 16; if (v16 > 15) v16 = 15;
                PUT8(v8); PUT8(v16);
            }
            {
                int c16 = 0, c64 = 0; for (int k = 0; k < 64; k++) { int v = c90h[k]; c64 += v; if (k < 16) c16 += v; }
                if (c16 > 15) c16 = 15; if (c64 > 15) c64 = 15;
                PUT8(c16); PUT8(c64);
                int dist = t - last90; if (dist > 15 || dist < 1) dist = 15; PUT8(dist);
                c16 = 0; c64 = 0; for (int k = 0; k < 64; k++) { int v = c50h[k]; c64 += v; if (k < 16) c16 += v; }
                if (c16 > 15) c16 = 15; if (c64 > 15) c64 = 15;
                PUT8(c16); PUT8(c64);
                dist = t - last50; if (dist > 15 || dist < 1) dist = 15; PUT8(dist);
            }
            {
                float a, b, v;
                a = (float)mf[0]; b = (float)mf[2]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; PUT8((int)v);
                a = (float)mf[1]; b = (float)mf[3]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; PUT8((int)v);
                a = (float)mf[3]; b = (float)mf[5]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; PUT8((int)v);
                a = (float)mf[5]; b = (float)mf[7]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; PUT8((int)v);
                a = (float)mf[4]; b = (float)mf[6]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; PUT8((int)v);
            }
            PUT8(qrun);
            {
                int b8 = (int)(e8*0.5); if (b8>44) b8=44; if (b8<0) b8=0;
                int b32 = (int)(e32*0.5); if (b32>44) b32=44; if (b32<0) b32=0;
                int b128 = (int)(e128*0.5); if (b128>44) b128=44; if (b128<0) b128=0;
                PUT8(b8); PUT8(b32); PUT8(b128);
            }
            {
                int b = 0;
                if (t > 0) { double mean = rsum_d / t; double var = rsq_d / t - mean*mean; if (var < 0) var = 0; b = (int)(sqrt(var)*0.5); if (b > 15) b = 15; }
                PUT8(b);
            }
            { int cnt64 = t < 64 ? t : 64; double f64 = (cnt64 > 0) ? (double)f64sum / cnt64 : 30.0; int b = (int)(f64*0.5); if (b>44) b=44; if (b<0) b=0; PUT8(b); }
            // med8, med16
            for (int mi = 0; mi < 2; mi++) {
                int K = mi == 0 ? 8 : 16; int n = t < K ? t : K;
                uint8_t tmp[16]; for (int j = 0; j < n; j++) tmp[j] = qbuf[(t-1-j) & 1023];
                for (int x = 1; x < n; x++) { uint8_t v = tmp[x]; int y = x-1; while (y >= 0 && tmp[y] > v) { tmp[y+1] = tmp[y]; y--; } tmp[y+1] = v; }
                int med = (n == 0) ? 127 : ((n & 1) ? tmp[n/2] : (tmp[n/2-1] + tmp[n/2]) / 2);
                PUT8(med);
            }
            // m512, m1024
            for (int mi = 0; mi < 2; mi++) {
                int K = mi == 0 ? 512 : 1024; int n = t < K ? t : K; int64_t sm = 0;
                for (int j = 0; j < n; j++) sm += qbuf[(t-1-j) & 1023];
                double mean = n > 0 ? (double)sm / n : 0.0; int b = (int)(mean*0.5); if (b>44) b=44; if (b<0) b=0; PUT8(b);
            }
            PUT8(t == 0 ? 127 : rmn); PUT8(t == 0 ? 127 : rmx);
            { int dd = t - lastdip; if (dd > 15) dd = 15; if (dd < 1) dd = 15; PUT8(dd); }
            {
                int cl = 0, ch = 0; for (int k = 1; k <= 16; k++) if (t >= k) { int v = qbuf[(t-k) & 1023]; if (v < 10) cl++; if (v > 40) ch++; }
                PUT8(cl > 15 ? 15 : cl); PUT8(ch > 15 ? 15 : ch);
            }
            // ---- sequence features ----
            int sp4 = t>=4?s[t-4]:4, sn4 = t+4<L?s[t+4]:4;
            int sp5 = t>=5?s[t-5]:4, sn5 = t+5<L?s[t+5]:4, sp6 = t>=6?s[t-6]:4, sn6 = t+6<L?s[t+6]:4;
            int sp7 = t>=7?s[t-7]:4, sn7 = t+7<L?s[t+7]:4;
            PUT8(base); PUT8(sp1); PUT8(sn1); PUT8(sp2); PUT8(sn2); PUT8(sp3); PUT8(sn3);
            PUT8(sp4); PUT8(sn4); PUT8(sp5); PUT8(sn5); PUT8(sp6); PUT8(sn6); PUT8(sp7); PUT8(sn7);
            int hp = hp_run; if (hp > 9) hp = 9;
            int hpn = 0; if (t+1 < L && s[t+1] == base) { int j = t+2; while (j < L && s[j] == base && hpn < 9) { hpn++; j++; } }
            PUT8(hp); PUT8(hpn);
            int hpl = bucket_hp(hp_run);
            int hpn_mk = 0; if (t+1 < L && s[t+1] == base) { int j = t+1; while (j < L && s[j] == base) { hpn_mk++; j++; } }
            int hpnl = bucket_hp(hpn_mk);
            PUT8(hpl); PUT8(hpnl); PUT8(hp_prev); PUT8(hp_prev2);
            int k9 = 16384;
            if (sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4) {
                uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
                k9 = (int)(((code * 2654435761ULL) >> 16) & 16383);
            }
            int k11 = 16384;
            if (sp5<4&&sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4&&sn5<4) {
                uint64_t code = sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5;
                k11 = (int)(((code * 2654435761ULL) >> 16) & 16383);
            }
            int k13 = 16384;
            if (sp6<4&&sp5<4&&sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4&&sn5<4&&sn6<4) {
                uint64_t code = sp6; code = code*4+sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5; code = code*4+sn6;
                k13 = (int)(((code * 2654435761ULL) >> 16) & 16383);
            }
            PUT8(k3); PUT16(k5); PUT16(k7); PUT16(k9); PUT16(k11); PUT16(k13);
            {
                int gc = 0; int lo = t-2; if (lo<0) lo=0; int hi = t+2; if (hi>L) hi=L;
                for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } PUT8(gc);
                gc = 0; lo = t-4; if (lo<0) lo=0; hi = t+4; if (hi>L) hi=L;
                for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } PUT8(gc);
                gc = 0; lo = t-8; if (lo<0) lo=0; hi = t+8; if (hi>L) hi=L;
                for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } PUT8(gc);
                gc = 0; lo = t-16; if (lo<0) lo=0; hi = t+16; if (hi>L) hi=L;
                for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } PUT8(gc);
            }
            {
                double v5 = (as5[k5] + (double)gmean5[k5]*4.0) / (ac5[k5] + 4.0);
                double v7 = (as7[k7] + (double)gmean7[k7]*4.0) / (ac7[k7] + 4.0);
                int b5 = (int)(v5*0.5); if (b5>44) b5=44; if (b5<0) b5=0;
                int b7 = (int)(v7*0.5); if (b7>44) b7=44; if (b7<0) b7=0;
                int g5 = (int)(gmean5[k5]*0.5); if (g5>44) g5=44; if (g5<0) g5=0;
                int g7 = (int)(gmean7[k7]*0.5); if (g7>44) g7=44; if (g7<0) g7=0;
                PUT8(b5); PUT8(b7); PUT8(g5); PUT8(g7);
                int hb = bucket_hp(hp_run); int bh = base*14 + hb;
                double v3 = (as3[k3] + (double)gm3[k3]*4.0) / (ac3[k3] + 4.0);
                double vbh = (asbh[bh] + (double)gmbh[bh]*4.0) / (acbh[bh] + 4.0);
                int b3 = (int)(v3*0.5); if (b3>44) b3=44; if (b3<0) b3=0;
                int bbh = (int)(vbh*0.5); if (bbh>44) bbh=44; if (bbh<0) bbh=0;
                PUT8(b3); PUT8(bbh);
            }
            // ---- position/read ----
            {
                int endpos = L - 1 - t;
                int posb = (t < 16) ? t : 16 + (ilog2i(t) < 24 ? ilog2i(t) : 24);
                int endb = (endpos < 16) ? endpos : 16 + (ilog2i(endpos) < 24 ? ilog2i(endpos) : 24);
                int posb2 = (t < 32) ? t : 32 + (ilog2i(t) < 8 ? ilog2i(t) : 8);
                int endb2 = (endpos < 32) ? endpos : 32 + (ilog2i(endpos) < 8 ? ilog2i(endpos) : 8);
                int relb = (int)((int64_t)t * 10 / L); if (relb > 9) relb = 9;
                PUT8(posb); PUT8(endb); PUT8(posb2); PUT8(endb2); PUT8(relb); PUT8(lenb); PUT8(lenb2);
                PUT8(flagb); PUT8(mapqb); PUT8(rmean_b); PUT8(rstd_b);
            }
            // ---- alignment ----
            {
                int m = match[t];
                int mp = t > 0 ? match[t-1] : 2;
                int mn = t + 1 < L ? match[t+1] : 2;
                PUT8(m); PUT8(mp); PUT8(mn);
                PUT8(indel[t]); PUT8(refhpv[t]); PUT8(refb[t]); PUT8(clip[t]);
            }
            // ---- v4 candidate features ----
            for (int k = 8; k < 16; k++) PUT8(qh[k]);
            for (int k = 3; k < 7; k++) { int d = (int)qh[k] - (int)qh[k+1] + 8; if (d < 0) d = 0; if (d > 16) d = 16; PUT8(d); }
            {
                int c16[8] = {0}, c64[8] = {0};
                for (int k = 1; k <= 64; k++) {
                    if (t < k) break;
                    int v = qbuf[(t - k) & 1023];
                    int b = v < 15 ? 0 : (v < 20 ? 1 : (v < 25 ? 2 : (v < 30 ? 3 : (v < 35 ? 4 : (v < 40 ? 5 : (v < 50 ? 6 : 7))))));
                    c64[b]++; if (k <= 16) c16[b]++;
                }
                for (int b = 0; b < 8; b++) PUT8(c16[b] > 16 ? 16 : c16[b]);
                for (int b = 0; b < 8; b++) PUT8(c64[b] > 64 ? 64 : c64[b]);
            }
            {
                int target = qh[0]; int dist = 16;
                for (int k = 2; k <= 16; k++) { if (t < k) break; if (qbuf[(t - k) & 1023] == target) { dist = k; break; } }
                PUT8(dist);
            }
            PUT8(qrun16);
            {
                int hpnx = 0;
                if (t + 1 < L && s[t+1] != base) { int b1 = s[t+1]; int j = t + 1; while (j < L && s[j] == b1 && hpnx < 13) { hpnx++; j++; } }
                int hppb = 0;
                if (t >= 1 && s[t-1] != base) { int b1 = s[t-1]; int j = t - 1; while (j >= 0 && s[j] == b1 && hppb < 13) { hppb++; j--; } }
                int lo = t - 8; if (lo < 0) lo = 0; int hi = t + 8; if (hi > L) hi = L;
                int hpmax = 1, run = 1; int seen = 0;
                for (int j = lo; j < hi; j++) {
                    if (j > lo && s[j] == s[j-1]) run++; else run = 1;
                    if (run > hpmax) hpmax = run;
                    if (s[j] < 4) seen |= (1 << s[j]);
                }
                if (hpmax > 14) hpmax = 14;
                int nd = 0; for (int b = 0; b < 4; b++) if (seen & (1 << b)) nd++;
                PUT8(hpnx); PUT8(hppb); PUT8(hpmax); PUT8(nd);
            }
            {
                int rk3 = 64;
                if (t >= 1 && t + 1 < L && refb[t-1] < 4 && refb[t] < 4 && refb[t+1] < 4) rk3 = (refb[t-1]*4 + refb[t])*4 + refb[t+1];
                int rk5 = 1024;
                if (t >= 2 && t + 2 < L && refb[t-2] < 4 && refb[t-1] < 4 && refb[t] < 4 && refb[t+1] < 4 && refb[t+2] < 4) {
                    uint64_t code = refb[t-2]; code = code*4+refb[t-1]; code = code*4+refb[t]; code = code*4+refb[t+1]; code = code*4+refb[t+2];
                    rk5 = (int)(((code * 2654435761ULL) >> 16) & 1023);
                }
                PUT8(rk3); PUT16(rk5);
            }
            {
                int m8 = 0, m32 = 0, i8 = 0, i32 = 0;
                for (int k = 1; k <= 32; k++) {
                    if (t < k) break;
                    if (match[t-k] == 1) { m32++; if (k <= 8) m8++; }
                    if (indel[t-k] == 0) { i32++; if (k <= 8) i8++; }
                }
                int md = 15;
                for (int k = 1; k <= 15; k++) {
                    if (t >= k && match[t-k] == 1) { md = k; break; }
                    if (t + k < L && match[t+k] == 1) { md = k; break; }
                }
                PUT8(m8); PUT8(m32); PUT8(md); PUT8(i8); PUT8(i32);
            }
            PUT8(read_mm_rate); PUT8(read_ind_rate); PUT8(read_clip_frac); PUT8(read_hp_frac);
            {
                int pa = ilog2i(r.pos + 1); if (pa > 31) pa = 31; if (r.pos < 0) pa = 0;
                int rp2 = (int)((int64_t)t * 32 / L); if (rp2 > 31) rp2 = 31;
                int pb3 = (t < 64) ? t : 64 + (ilog2i(t) < 20 ? ilog2i(t) : 20);
                int ep = L - 1 - t;
                int eb3 = (ep < 64) ? ep : 64 + (ilog2i(ep) < 20 ? ilog2i(ep) : 20);
                int l2 = ilog2i(L); int lb3 = l2 * 2 + ((L >= (1 << l2) + (l2 > 0 ? (1 << (l2 - 1)) : 0)) ? 1 : 0); if (lb3 > 41) lb3 = 41;
                PUT8(pa); PUT8(rp2); PUT8(pb3); PUT8(eb3); PUT8(lb3);
            }
            PUT8(rfrac_low); PUT8(rfrac_high); PUT8(rfrac_90); PUT8(rmean_first); PUT8(rmean_last); PUT8(rmed);
            {
                int q1 = qh[0];
                PUT16(q1 * 5 + base);
                PUT16(q1 * 14 + hpl);
                PUT16(q1 * 3 + match[t]);
                int relb2 = (int)((int64_t)t * 10 / L); if (relb2 > 9) relb2 = 9;
                PUT16(q1 * 10 + relb2);
                PUT8(base * 14 + hpl);
                int rb16 = rmean_b / 6; if (rb16 > 15) rb16 = 15;
                PUT16(q1 * 16 + rb16);
            }
            PUT8(prev_rmean_b); PUT8(prev_rstd_b);
            }
            // ---- update state with q ----
            for (int i = 0; i < 8; i++) {
                int K = Ks[i]; sum[i] += q;
                if (t + 1 > K) { int old = qbuf[(t + 1 - K - 1) & 1023]; sum[i] -= old; }
            }
            sq8 += (int64_t)q*q; if (t + 1 > 8) { int old = qbuf[(t + 1 - 8 - 1) & 1023]; sq8 -= (int64_t)old*old; }
            sq32 += (int64_t)q*q; if (t + 1 > 32) { int old = qbuf[(t + 1 - 32 - 1) & 1023]; sq32 -= (int64_t)old*old; }
            rsum += q;
            if (f64cnt < 64) { f64sum += q; f64cnt++; }
            int dd = 0; if (t > 0) { int prev = qbuf[(t-1) & 1023]; dd = q - prev; if (dd < 0) dd = -dd; }
            for (int k = 15; k >= 1; k--) dhist[k] = dhist[k-1]; dhist[0] = (uint8_t)dd;
            for (int k = 63; k >= 1; k--) { c90h[k] = c90h[k-1]; c50h[k] = c50h[k-1]; }
            c90h[0] = (q == 90) ? 1 : 0; c50h[0] = (q == 50) ? 1 : 0;
            if (q == 90) last90 = t; if (q == 50) last50 = t; if (q < 10) lastdip = t;
            if (t > 0 && q == qbuf[(t-1) & 1023]) { qrun++; if (qrun > 9) qrun = 9; } else qrun = 1;
            for (int k = 15; k >= 1; k--) qh[k] = qh[k-1]; qh[0] = (uint8_t)q;
            if (t > 0 && q == qbuf[(t-1) & 1023]) { qrun16++; if (qrun16 > 16) qrun16 = 16; } else qrun16 = 1;
            qbuf[t & 1023] = (uint8_t)q;
            e8 += ((double)q - e8) / 8.0; e32 += ((double)q - e32) / 32.0; e128 += ((double)q - e128) / 128.0;
            rsum_d += q; rsq_d += (double)q*q;
            if (q < rmn) rmn = q; if (q > rmx) rmx = q;
            as5[k5] += q; ac5[k5]++; as7[k7] += q; ac7[k7]++;
            { int hb = bucket_hp(hp_run); int bh = base*14 + hb; as3[k3] += q; ac3[k3]++; asbh[bh] += q; acbh[bh]++; }
            hp_prev2 = hp_prev; hp_prev = hp_run; if (hp_prev > 9) hp_prev = 9;
            if (t + 1 < L && s[t+1] == base) hp_run++; else hp_run = (t + 1 < L) ? 1 : 0;
        }
        g += (L + pstride - 1) / pstride;
        prev_rmean_b = rmean_b; prev_rstd_b = rstd_b;
    }
    fprintf(stderr, "wrote %lld positions\n", (long long)g);
    // save npy files
    #define SAVE_NPY(name, ptr, dtype, n) do { \
        char pth[1024]; snprintf(pth, sizeof(pth), "%s/%s.npy", outdir, name); \
        FILE *o = fopen(pth, "wb"); \
        const char *hdr = "{\"descr\": \"" dtype "\", \"fortran_order\": False, \"shape\": [" #n "], }"; \
        char hb[256]; int hl = snprintf(hb, sizeof(hb), "%s", hdr); \
        int pad = 64 - ((10 + hl + 1) % 64); if (pad == 64) pad = 0; \
        uint8_t pre[10] = {0x93,'N','U','M','P','Y',1,0,0,0}; \
        uint16_t hlen = (uint16_t)(hl + 1 + pad); \
        fwrite(pre, 1, 8, o); fwrite(&hlen, 2, 1, o); fwrite(hb, 1, hl, o); \
        for (int pi = 0; pi < pad + 1; pi++) fputc(' ', o); \
        fwrite(ptr, 1, (size_t)(n) * (dtype[1] == 'u' && dtype[2] == '1' ? 1 : 2), o); fclose(o); \
    } while(0)
    // write manifest
    char mp[1024]; snprintf(mp, sizeof(mp), "%s/manifest.txt", outdir);
    FILE *mf = fopen(mp, "w");
    for (int f = 0; f < NFEAT; f++) {
        char pth[1024]; snprintf(pth, sizeof(pth), "%s/%s.npy", outdir, FDEFS[f].name);
        FILE *o = fopen(pth, "wb");
        char hb[256]; int hl = snprintf(hb, sizeof(hb), "{\"descr\": \"%s\", \"fortran_order\": False, \"shape\": (%lld,), }", FDEFS[f].u16 ? "<u2" : "|u1", (long long)Ntot);
        int pad = 64 - ((10 + hl + 1) % 64); if (pad == 64) pad = 0;
        uint8_t pre[10] = {0x93,'N','U','M','P','Y',1,0,0,0};
        uint16_t hlen = (uint16_t)(hl + 1 + pad);
        fwrite(pre, 1, 8, o); fwrite(&hlen, 2, 1, o); fwrite(hb, 1, hl, o);
        for (int pi = 0; pi < pad + 1; pi++) fputc(' ', o);
        fwrite(F[f], 1, (size_t)Ntot * (FDEFS[f].u16 ? 2 : 1), o); fclose(o);
        fprintf(mf, "%s %d %d %d\n", FDEFS[f].name, FDEFS[f].card, FDEFS[f].dim, FDEFS[f].u16);
    }
    fclose(mf);
    { char pth[1024]; snprintf(pth, sizeof(pth), "%s/q.npy", outdir); FILE *o = fopen(pth, "wb");
      char hb[256]; int hl = snprintf(hb, sizeof(hb), "{\"descr\": \"|u1\", \"fortran_order\": False, \"shape\": (%lld,), }", (long long)Ntot);
      int pad = 64 - ((10 + hl + 1) % 64); if (pad == 64) pad = 0;
      uint8_t pre[10] = {0x93,'N','U','M','P','Y',1,0,0,0}; uint16_t hlen = (uint16_t)(hl + 1 + pad);
      fwrite(pre, 1, 8, o); fwrite(&hlen, 2, 1, o); fwrite(hb, 1, hl, o); for (int pi = 0; pi < pad + 1; pi++) fputc(' ', o);
      fwrite(Q, 1, Ntot, o); fclose(o); }
    { char pth[1024]; snprintf(pth, sizeof(pth), "%s/read_id.npy", outdir); FILE *o = fopen(pth, "wb");
      char hb[256]; int hl = snprintf(hb, sizeof(hb), "{\"descr\": \"<i4\", \"fortran_order\": False, \"shape\": (%lld,), }", (long long)Ntot);
      int pad = 64 - ((10 + hl + 1) % 64); if (pad == 64) pad = 0;
      uint8_t pre[10] = {0x93,'N','U','M','P','Y',1,0,0,0}; uint16_t hlen = (uint16_t)(hl + 1 + pad);
      fwrite(pre, 1, 8, o); fwrite(&hlen, 2, 1, o); fwrite(hb, 1, hl, o); for (int pi = 0; pi < pad + 1; pi++) fputc(' ', o);
      fwrite(RID, 4, Ntot, o); fclose(o); }
    return 0;
}
