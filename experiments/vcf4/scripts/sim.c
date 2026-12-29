#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint32_t RECIP[1030];
static uint32_t LIMIT = 1024;

static void init_recip(void) {
    for (int i = 0; i < 1028; i++) RECIP[i] = (uint32_t)((1u << 24) / (2u * i + 2u));
}

static inline uint32_t model_prob(uint32_t c) {
    uint32_t n0 = c & 0xFFFF, n1 = c >> 16, n = n0 + n1;
    uint32_t p1 = (uint32_t)((((uint64_t)(2 * n1 + 1) * RECIP[n]) >> 12));
    uint32_t p0 = 4096 - p1;
    if (p0 < 1) p0 = 1;
    else if (p0 > 4095) p0 = 4095;
    return p0;
}

static inline void model_update(uint32_t *c, int bit, uint32_t limit) {
    uint32_t x = *c;
    uint32_t n0 = x & 0xFFFF, n1 = x >> 16;
    uint32_t a = n0 + (bit == 0 ? 1u : 0u);
    uint32_t b = n1 + (bit == 1 ? 1u : 0u);
    if (a + b >= limit) *c = ((a + 1) >> 1) | (((b + 1) >> 1) << 16);
    else *c = a | (b << 16);
}

static inline double bit_cost(uint32_t p0, int bit) {
    uint32_t p = bit ? (4096 - p0) : p0;
    return -log2((double)p / 4096.0);
}

typedef struct {
    int nctx;
    int nbits;
    uint32_t *counts;
    uint32_t limit;
} Tree;

typedef struct {
    int nctx;
    uint32_t *counts;
    uint32_t limit;
} Bits;

static Tree tree_new(int nctx, int nbits, uint32_t limit) {
    Tree t; t.nctx = nctx; t.nbits = nbits; t.limit = limit;
    t.counts = calloc((size_t)nctx * (1u << nbits), sizeof(uint32_t));
    return t;
}
static void tree_free(Tree *t) { free(t->counts); t->counts = NULL; }
static inline double tree_enc(Tree *t, uint32_t ctx, uint32_t sym) {
    size_t base = (size_t)ctx << t->nbits;
    uint32_t mm = 1;
    double cost = 0;
    for (int i = t->nbits - 1; i >= 0; i--) {
        int bit = (sym >> i) & 1;
        uint32_t *c = &t->counts[base + mm];
        uint32_t p0 = model_prob(*c);
        cost += bit_cost(p0, bit);
        model_update(c, bit, t->limit);
        mm = (mm << 1) | (uint32_t)bit;
    }
    return cost;
}
static Bits bits_new(int nctx, uint32_t limit) {
    Bits b; b.nctx = nctx; b.limit = limit;
    b.counts = calloc((size_t)nctx, sizeof(uint32_t));
    return b;
}
static void bits_free(Bits *b) { free(b->counts); b->counts = NULL; }
static inline double bits_enc(Bits *b, uint32_t ctx, int bit) {
    uint32_t *c = &b->counts[ctx];
    uint32_t p0 = model_prob(*c);
    double cost = bit_cost(p0, bit);
    model_update(c, bit, b->limit);
    return cost;
}

// data arrays
static int32_t N;
static int32_t *pos_a; static int16_t *chrom_a; static uint8_t *cls_a, *nalt_a, *gtq_a, *gtt_a;
static int32_t *qqq_a, *qqt_a;
static uint8_t *bi_a, *bd_a, *bk_a, *bvt_a, *blt_a, *fmt_a, *snpref_a, *snpalt_a, *regconf_a, *acls_a, *gtqid_a, *gttid_a, *tbi_a, *tbd_a, *tbk_a, *tbvt_a, *tblt_a;
static uint16_t *reg_a, *rlen_a, *alen_a;
static int32_t *bsdelta_a;
static uint32_t *bucket_a;

static void load_bin(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror("open"); exit(1); }
    if (fread(&N, 4, 1, f) != 1) exit(1);
    size_t n = (size_t)N;
#define RD(ptr, type, count) do { ptr = malloc(sizeof(type)*(count)); if (fread(ptr, sizeof(type), (count), f) != (count)) { fprintf(stderr, "short read %s\n", #ptr); exit(1); } } while(0)
    RD(pos_a, int32_t, n); RD(chrom_a, int16_t, n); RD(cls_a, uint8_t, n); RD(nalt_a, uint8_t, n);
    RD(gtq_a, uint8_t, n); RD(gtt_a, uint8_t, n); RD(qqq_a, int32_t, n); RD(qqt_a, int32_t, n);
    RD(bi_a, uint8_t, n); RD(bd_a, uint8_t, n); RD(bk_a, uint8_t, n); RD(bvt_a, uint8_t, n); RD(blt_a, uint8_t, n);
    RD(reg_a, uint16_t, n); RD(fmt_a, uint8_t, n); RD(bsdelta_a, int32_t, n); RD(rlen_a, uint16_t, n); RD(alen_a, uint16_t, n);
    RD(snpref_a, uint8_t, n); RD(snpalt_a, uint8_t, n); RD(regconf_a, uint8_t, n); RD(acls_a, uint8_t, n);
    RD(gtqid_a, uint8_t, n); RD(gttid_a, uint8_t, n); RD(tbi_a, uint8_t, n); RD(tbd_a, uint8_t, n);
    RD(tbk_a, uint8_t, n); RD(tbvt_a, uint8_t, n); RD(tblt_a, uint8_t, n);
    fclose(f);
    bucket_a = malloc(sizeof(uint32_t)*(size_t)N);
    int prev_chrom = -1; int64_t prev_pos = 0;
    for (int i = 0; i < N; i++) {
        int chrom = chrom_a[i];
        if (chrom != prev_chrom) { prev_pos = 0; prev_chrom = chrom; }
        int64_t delta = (int64_t)pos_a[i] - prev_pos;
        prev_pos = pos_a[i];
        uint64_t u = delta >= 0 ? (uint64_t)(delta*2) : (uint64_t)(-delta*2-1);
        bucket_a[i] = u == 0 ? 0 : (uint32_t)(64 - __builtin_clzll(u));
    }
}

// ---------- QQ VCF3 emulation (per-sample Cols) ----------
static double qq_v3(int start, int end, int blocks) {
    // sample 0 (TRUTH) and sample 1 (QUERY) each have their own QQ Col
    Bits dot[2] = { bits_new(12, LIMIT), bits_new(12, LIMIT) };
    Bits canon[2] = { bits_new(1, LIMIT), bits_new(1, LIMIT) };
    Bits csame = bits_new(1, LIMIT);
    Tree hi[2] = { tree_new(1120, 8, LIMIT), tree_new(1120, 8, LIMIT) };
    Tree lo[2] = { tree_new(256, 6, LIMIT), tree_new(256, 6, LIMIT) };
    double total = 0;
    int chunk = (end - start + blocks - 1) / blocks;
    if (chunk < 1) chunk = 1;
    for (int i = start; i < end; i++) {
        if (blocks > 1 && i > start && ((i - start) % chunk) == 0) {
            for (int s = 0; s < 2; s++) {
                memset(dot[s].counts, 0, sizeof(uint32_t)*12);
                memset(canon[s].counts, 0, sizeof(uint32_t));
                memset(hi[s].counts, 0, sizeof(uint32_t)*(size_t)1120*256);
                memset(lo[s].counts, 0, sizeof(uint32_t)*256*64);
            }
            memset(csame.counts, 0, sizeof(uint32_t));
        }
        uint32_t reg = reg_a[i];
        int qqt = qqt_a[i];
        int qqq = qqq_a[i];
        // sample 0 TRUTH
        int gtt_dot = (gtt_a[i] == 0) ? 1 : 0;
        uint32_t dctx0 = (uint32_t)(gtt_dot * 6 + (tbd_a[i] < 5 ? tbd_a[i] : 5));
        if (qqt < 0) {
            total += bits_enc(&dot[0], dctx0, 1);
        } else {
            total += bits_enc(&dot[0], dctx0, 0);
            total += bits_enc(&canon[0], 0, 0);
            uint32_t qctx = (uint32_t)(((gtt_a[i] < 6 ? gtt_a[i] : 6) * 10 + (tbi_a[i] < 9 ? tbi_a[i] : 9)) * 16 + (reg & 15));
            uint32_t hi_v = (uint32_t)qqt >> 6, lo_v = (uint32_t)qqt & 63;
            total += tree_enc(&hi[0], qctx, hi_v);
            total += tree_enc(&lo[0], hi_v, lo_v);
        }
        // sample 1 QUERY
        int gtq_dot = (gtq_a[i] == 0) ? 1 : 0;
        uint32_t dctx1 = (uint32_t)(gtq_dot * 6 + (bd_a[i] < 5 ? bd_a[i] : 5));
        if (qqt >= 0) {
            int same = (qqq == qqt) ? 1 : 0;
            total += bits_enc(&csame, 0, same);
            if (same) continue;
        }
        if (qqq < 0) {
            total += bits_enc(&dot[1], dctx1, 1);
        } else {
            total += bits_enc(&dot[1], dctx1, 0);
            total += bits_enc(&canon[1], 0, 0);
            uint32_t qctx1 = (uint32_t)(((gtq_a[i] < 6 ? gtq_a[i] : 6) * 10 + (bi_a[i] < 9 ? bi_a[i] : 9)) * 16 + (reg & 15));
            uint32_t hi1 = (uint32_t)qqq >> 6, lo1 = (uint32_t)qqq & 63;
            total += tree_enc(&hi[1], qctx1, hi1);
            total += tree_enc(&lo[1], hi1, lo1);
        }
    }
    for (int s = 0; s < 2; s++) { bits_free(&dot[s]); bits_free(&canon[s]); tree_free(&hi[s]); tree_free(&lo[s]); }
    bits_free(&csame);
    return total;
}


// ---------- QQ variants ----------
static inline double mix_cost(uint32_t *ps, int k, int bit, double *costs) {
    uint32_t sum = 0;
    for (int j = 0; j < k; j++) sum += ps[j];
    uint32_t pm = sum / (uint32_t)k;
    if (pm < 1) pm = 1; else if (pm > 4095) pm = 4095;
    *costs += bit_cost(pm, bit);
    return (double)pm;
}

// variant:
// 0 v3; 1 phi5; 2 phi6; 3 phi7; 4 mix v3+phi5; 5 mix v3+phi6;
// 6 mix v3+posbl4; 7 mix v3+phi6+posbl4; 8 noreg(gt*bi); 9 mix v3+noreg;
// 10 mix v3+phi6+posbl4+prevgt; 11 mix v3+regfull? ; 12 phi6 single with nctx=qctx*4
static double qq_variant(int variant, int blocks) {
    Bits dot[2] = { bits_new(12, LIMIT), bits_new(12, LIMIT) };
    Bits canon[2] = { bits_new(1, LIMIT), bits_new(1, LIMIT) };
    Bits csame = bits_new(1, LIMIT);
    Tree lo[2] = { tree_new(256, 6, LIMIT), tree_new(256, 6, LIMIT) };
    int nmodel = 1;
    int nctx[3] = {1120, 1120, 1120};
    if (variant == 1) { nctx[0] = 8960; }
    else if (variant == 2) { nctx[0] = 4480; }
    else if (variant == 3) { nctx[0] = 2240; }
    else if (variant == 4 || variant == 5 || variant == 6 || variant == 7 || variant == 10) { nmodel = 2; nctx[0] = 1120; nctx[1] = variant == 4 ? 896 : (variant == 6 ? 280 : 280); }
    else if (variant == 8) { nctx[0] = 70; }
    else if (variant == 9) { nmodel = 2; nctx[0] = 1120; nctx[1] = 70; }
    if (variant == 7) { nmodel = 3; nctx[2] = 280; }
    if (variant == 10) { nmodel = 3; nctx[2] = 280; }
    Tree hi[2][3];
    for (int s = 0; s < 2; s++) for (int j = 0; j < 3; j++) hi[s][j] = tree_new(nctx[j], 8, LIMIT);
    double total = 0;
    int chunk = (N + blocks - 1) / blocks; if (chunk < 1) chunk = 1;
    uint32_t prev_hi[2] = {0,0};
    int prev_gtq = 0;
    for (int i = 0; i < N; i++) {
        if (blocks > 1 && i > 0 && (i % chunk) == 0) {
            for (int s = 0; s < 2; s++) {
                memset(dot[s].counts, 0, sizeof(uint32_t)*12);
                memset(canon[s].counts, 0, sizeof(uint32_t));
                memset(lo[s].counts, 0, sizeof(uint32_t)*256*64);
                for (int j = 0; j < 3; j++) memset(hi[s][j].counts, 0, sizeof(uint32_t)*(size_t)nctx[j]*256);
                prev_hi[s] = 0;
            }
            memset(csame.counts, 0, sizeof(uint32_t));
            prev_gtq = 0;
        }
        uint32_t reg = reg_a[i];
        int qqt = qqt_a[i], qqq = qqq_a[i];
        uint32_t bl = bucket_a[i];
        // sample 0
        {
            int s = 0;
            int gtt_dot = (gtt_a[i] == 0) ? 1 : 0;
            uint32_t dctx = (uint32_t)(gtt_dot * 6 + (tbd_a[i] < 5 ? tbd_a[i] : 5));
            if (qqt < 0) {
                total += bits_enc(&dot[s], dctx, 1);
            } else {
                total += bits_enc(&dot[s], dctx, 0);
                total += bits_enc(&canon[s], 0, 0);
                uint32_t gtc = gtt_a[i] < 6 ? gtt_a[i] : 6;
                uint32_t bic = tbi_a[i] < 9 ? tbi_a[i] : 9;
                uint32_t qctx = (gtc * 10 + bic) * 16 + (reg & 15);
                uint32_t hi_v = (uint32_t)qqt >> 6, lo_v = (uint32_t)qqt & 63;
                // contexts per model
                uint32_t ctxs[3];
                ctxs[0] = (variant == 1 || variant == 2 || variant == 3) ? (qctx * (variant == 1 ? 8 : (variant == 2 ? 4 : 2)) + (prev_hi[s] >> (variant == 1 ? 5 : (variant == 2 ? 6 : 7))))
                          : (variant == 8 ? (gtc * 10 + bic)
                          : qctx);
                if (variant == 4) ctxs[1] = (gtc * 10 + bic) * 8 + (prev_hi[s] >> 5);
                else if (variant == 5 || variant == 7 || variant == 10) ctxs[1] = (gtc * 10 + bic) * 4 + (prev_hi[s] >> 6);
                else if (variant == 6) ctxs[1] = (gtc * 10 + bic) * 4 + (bl < 3 ? bl : 3);
                else if (variant == 9) ctxs[1] = (gtc * 10 + bic);
                if (variant == 7 || variant == 10) ctxs[2] = (gtc * 10 + bic) * 4 + (bl < 3 ? bl : 3);
                // tree encode with mixing
                {
                    size_t bases[3]; uint32_t mms[3]; int nbits = 8;
                    for (int j = 0; j < nmodel; j++) { bases[j] = (size_t)ctxs[j] << nbits; mms[j] = 1; }
                    for (int b = nbits - 1; b >= 0; b--) {
                        int bit = (hi_v >> b) & 1;
                        uint32_t p0s[3];
                        for (int j = 0; j < nmodel; j++) p0s[j] = model_prob(hi[s][j].counts[bases[j] + mms[j]]);
                        uint32_t psum = 0;
                        for (int j = 0; j < nmodel; j++) psum += p0s[j];
                        uint32_t pm = psum / (uint32_t)nmodel;
                        if (pm < 1) pm = 1; else if (pm > 4095) pm = 4095;
                        total += bit_cost(pm, bit);
                        for (int j = 0; j < nmodel; j++) {
                            model_update(&hi[s][j].counts[bases[j] + mms[j]], bit, LIMIT);
                            mms[j] = (mms[j] << 1) | (uint32_t)bit;
                        }
                    }
                }
                total += tree_enc(&lo[s], hi_v, lo_v);
                prev_hi[s] = hi_v;
            }
        }
        // sample 1
        {
            int s = 1;
            int gtq_dot = (gtq_a[i] == 0) ? 1 : 0;
            uint32_t dctx = (uint32_t)(gtq_dot * 6 + (bd_a[i] < 5 ? bd_a[i] : 5));
            int do_full = 1;
            if (qqt >= 0) {
                int same = (qqq == qqt) ? 1 : 0;
                total += bits_enc(&csame, 0, same);
                if (same) do_full = 0;
            }
            if (do_full) {
                if (qqq < 0) {
                    total += bits_enc(&dot[s], dctx, 1);
                } else {
                    total += bits_enc(&dot[s], dctx, 0);
                    total += bits_enc(&canon[s], 0, 0);
                    uint32_t gtc = gtq_a[i] < 6 ? gtq_a[i] : 6;
                    uint32_t bic = bi_a[i] < 9 ? bi_a[i] : 9;
                    uint32_t qctx = (gtc * 10 + bic) * 16 + (reg & 15);
                    uint32_t hi_v = (uint32_t)qqq >> 6, lo_v = (uint32_t)qqq & 63;
                    uint32_t ctxs[3];
                    ctxs[0] = (variant == 1 || variant == 2 || variant == 3) ? (qctx * (variant == 1 ? 8 : (variant == 2 ? 4 : 2)) + (prev_hi[s] >> (variant == 1 ? 5 : (variant == 2 ? 6 : 7))))
                              : (variant == 8 ? (gtc * 10 + bic)
                              : qctx);
                    if (variant == 4) ctxs[1] = (gtc * 10 + bic) * 8 + (prev_hi[s] >> 5);
                    else if (variant == 5 || variant == 7 || variant == 10) ctxs[1] = (gtc * 10 + bic) * 4 + (prev_hi[s] >> 6);
                    else if (variant == 6) ctxs[1] = (gtc * 10 + bic) * 4 + (bl < 3 ? bl : 3);
                    else if (variant == 9) ctxs[1] = (gtc * 10 + bic);
                    if (variant == 7 || variant == 10) ctxs[2] = (gtc * 10 + bic) * 4 + (bl < 3 ? bl : 3);
                    {
                        size_t bases[3]; uint32_t mms[3]; int nbits = 8;
                        for (int j = 0; j < nmodel; j++) { bases[j] = (size_t)ctxs[j] << nbits; mms[j] = 1; }
                        for (int b = nbits - 1; b >= 0; b--) {
                            int bit = (hi_v >> b) & 1;
                            uint32_t p0s[3];
                            for (int j = 0; j < nmodel; j++) p0s[j] = model_prob(hi[s][j].counts[bases[j] + mms[j]]);
                            uint32_t psum = 0;
                            for (int j = 0; j < nmodel; j++) psum += p0s[j];
                            uint32_t pm = psum / (uint32_t)nmodel;
                            if (pm < 1) pm = 1; else if (pm > 4095) pm = 4095;
                            total += bit_cost(pm, bit);
                            for (int j = 0; j < nmodel; j++) {
                                model_update(&hi[s][j].counts[bases[j] + mms[j]], bit, LIMIT);
                                mms[j] = (mms[j] << 1) | (uint32_t)bit;
                            }
                        }
                    }
                    total += tree_enc(&lo[s], hi_v, lo_v);
                    prev_hi[s] = hi_v;
                }
            }
        }
        prev_gtq = gtq_a[i];
    }
    for (int s = 0; s < 2; s++) { bits_free(&dot[s]); bits_free(&canon[s]); tree_free(&lo[s]); for (int j = 0; j < 3; j++) tree_free(&hi[s][j]); }
    bits_free(&csame);
    return total;
}



// ---------- REGIONS variants (tree model only; ignores new-string costs) ----------
static double regions_variant(int variant, int blocks) {
    int nmodel = 1;
    int nctx[3] = {512, 512, 512};
    if (variant == 1) nctx[0] = 264;
    else if (variant == 2) nctx[0] = 2112;
    else if (variant == 3) nctx[0] = 4224;
    else if (variant == 4) { nmodel = 2; nctx[0] = 512; nctx[1] = 132; }
    else if (variant == 5) { nmodel = 2; nctx[0] = 512; nctx[1] = 264; }
    else if (variant == 6) { nmodel = 2; nctx[0] = 512; nctx[1] = 132*16; }
    else if (variant == 7) { nctx[0] = 132*2*4; } // prev_id*2+is_snp, bucket4
    else if (variant == 8) { nctx[0] = 128*2*8; }
    else if (variant == 9) { nctx[0] = 64*2*8; }
    else if (variant == 10) { nctx[0] = 32*2*8; }
    else if (variant == 11) { nctx[0] = 128*2*16; }
    else if (variant == 12) { nctx[0] = 64*2*16; }
    Tree t[3];
    for (int j = 0; j < 3; j++) t[j] = tree_new(nctx[j], 8, LIMIT);
    Bits newb = bits_new(1, LIMIT);
    double total = 0;
    int chunk = (N + blocks - 1) / blocks; if (chunk < 1) chunk = 1;
    uint32_t prev_id = 0;
    int prev_chrom = -1; int64_t prev_pos = 0; uint32_t prev_bucket = 0; uint32_t prev_conf = 0;
    uint32_t hist[4] = {0,0,0,0}; uint32_t hist_n = 0;
    int local_map[256]; int dict_len = 0;
    for (int j = 0; j < 256; j++) local_map[j] = -1;
    for (int i = 0; i < N; i++) {
        if (blocks > 1 && i > 0 && (i % chunk) == 0) {
            for (int j = 0; j < nmodel; j++) memset(t[j].counts, 0, sizeof(uint32_t)*(size_t)nctx[j]*256);
            memset(newb.counts, 0, sizeof(uint32_t));
            prev_id = 0; dict_len = 0;
            for (int j = 0; j < 256; j++) local_map[j] = -1;
            prev_chrom = -1; prev_pos = 0; prev_bucket = 0; prev_conf = 0;
            hist[0]=hist[1]=hist[2]=hist[3]=0; hist_n = 0;
        }
        int chrom = chrom_a[i];
        if (chrom != prev_chrom) { prev_pos = 0; prev_conf = 0; hist[0]=hist[1]=hist[2]=hist[3]=0; hist_n=0; prev_chrom = chrom; }
        int64_t pos = pos_a[i]; int64_t delta = pos - prev_pos; prev_pos = pos;
        uint64_t u = delta >= 0 ? (uint64_t)(delta*2) : (uint64_t)(-delta*2-1);
        uint32_t bucket = u == 0 ? 0 : (uint32_t)(64 - __builtin_clzll(u));
        prev_bucket = bucket;
        uint32_t is_snp = cls_a[i] == 0 ? 1 : 0;
        uint32_t rid_global = reg_a[i];
        uint32_t rid;
        int is_new = 0;
        if (local_map[rid_global] < 0) {
            is_new = 1;
            total += bits_enc(&newb, 0, 1);
            if (dict_len < 255) { local_map[rid_global] = dict_len; rid = dict_len; dict_len++; }
            else { local_map[rid_global] = 255; rid = 255; }
            prev_id = rid;
            // new string cost ignored
        } else {
            rid = (uint32_t)local_map[rid_global];
            total += bits_enc(&newb, 0, 0);
            uint32_t b15 = prev_bucket < 15 ? prev_bucket : 15;
            uint32_t ctxs[3];
            if (variant == 0) ctxs[0] = ((prev_id & 15) * 2 + is_snp) * 16 + b15;
            else if (variant == 1) ctxs[0] = prev_id * 2 + is_snp;
            else if (variant == 2) ctxs[0] = (prev_id * 2 + is_snp) * 8 + (prev_bucket < 7 ? prev_bucket : 7);
            else if (variant == 3) ctxs[0] = (prev_id * 2 + is_snp) * 16 + b15;
            else if (variant == 4) { ctxs[0] = ((prev_id & 15) * 2 + is_snp) * 16 + b15; ctxs[1] = prev_id; }
            else if (variant == 5) { ctxs[0] = ((prev_id & 15) * 2 + is_snp) * 16 + b15; ctxs[1] = prev_id * 2 + is_snp; }
            else if (variant == 6) { ctxs[0] = ((prev_id & 15) * 2 + is_snp) * 16 + b15; ctxs[1] = prev_id * 16 + b15; }
            else if (variant == 7) { ctxs[0] = (prev_id * 2 + is_snp) * 4 + (prev_bucket < 3 ? prev_bucket : 3); }
            else if (variant == 8) { ctxs[0] = ((prev_id & 127) * 2 + is_snp) * 8 + (prev_bucket < 7 ? prev_bucket : 7); }
            else if (variant == 9) { ctxs[0] = ((prev_id & 63) * 2 + is_snp) * 8 + (prev_bucket < 7 ? prev_bucket : 7); }
            else if (variant == 10) { ctxs[0] = ((prev_id & 31) * 2 + is_snp) * 8 + (prev_bucket < 7 ? prev_bucket : 7); }
            else if (variant == 11) { ctxs[0] = ((prev_id & 127) * 2 + is_snp) * 16 + b15; }
            else { ctxs[0] = ((prev_id & 63) * 2 + is_snp) * 16 + b15; }
            // encode symbol rid (8 bits) with optional mixing
            size_t bases[3]; uint32_t mms[3];
            for (int j = 0; j < nmodel; j++) { bases[j] = (size_t)ctxs[j] << 8; mms[j] = 1; }
            for (int b = 7; b >= 0; b--) {
                int bit = (rid >> b) & 1;
                uint32_t p0s[3];
                for (int j = 0; j < nmodel; j++) p0s[j] = model_prob(t[j].counts[bases[j] + mms[j]]);
                uint32_t psum = 0; for (int j = 0; j < nmodel; j++) psum += p0s[j];
                uint32_t pm = psum / (uint32_t)nmodel;
                if (pm < 1) pm = 1; else if (pm > 4095) pm = 4095;
                total += bit_cost(pm, bit);
                for (int j = 0; j < nmodel; j++) {
                    model_update(&t[j].counts[bases[j] + mms[j]], bit, LIMIT);
                    mms[j] = (mms[j] << 1) | (uint32_t)bit;
                }
            }
            prev_id = rid;
        }
        (void)is_new;
        prev_conf = regconf_a[i];
    }
    for (int j = 0; j < 3; j++) tree_free(&t[j]);
    bits_free(&newb);
    return total;
}

// ---------- QQ logistic mixing v2 ----------
static double STRETCH[4097];
static double SQUASH_TAB[2001];
static void init_mix_tables(void) {
    for (int i = 1; i <= 4095; i++) STRETCH[i] = log((double)(4096 - i) / (double)i);
    STRETCH[0] = 8.0; STRETCH[4096] = -8.0;
    for (int i = 0; i <= 2000; i++) {
        double sv = (i - 1000) / 100.0;
        double p = 4096.0 / (1.0 + exp(-sv));
        if (p < 1) p = 1; if (p > 4095) p = 4095;
        SQUASH_TAB[i] = p;
    }
}
static inline uint32_t squash(double s) {
    int idx = (int)llround(s * 100.0) + 1000;
    if (idx < 0) idx = 0; if (idx > 2000) idx = 2000;
    return (uint32_t)SQUASH_TAB[idx];
}

static int model_nctx(int id) {
    switch (id) {
        case 0: return 1120; // v3
        case 1: return 70;   // gt*bi
        case 2: return 560;  // gt*bi*phi>>5
        case 3: return 9240; // gt*bi*regfull
        case 4: return 560;  // gt*bi*bl8
        case 5: return 132;  // reg
        case 6: return 16;   // phi>>4
        case 7: return 560;  // gt*bi*bk
        case 8: return 560;  // gt*bi*bd
        case 9: return 128;  // reg16*bk
        case 10: return 128; // reg16*bd
        case 11: return 80;  // bi*phi>>5
        case 12: return 80;  // bi*bl8
        case 13: return 280; // gt*bi*prev_cls*cls
        case 14: return 160; // phi>>4*bi
        default: return 1;
    }
}
static inline uint32_t model_ctx(int id, uint32_t gtc, uint32_t bic, uint32_t bdc, uint32_t bkc, uint32_t reg, uint32_t phi, uint32_t bl, int pcls, int cls) {
    switch (id) {
        case 0: return (gtc * 10 + bic) * 16 + (reg & 15);
        case 1: return gtc * 10 + bic;
        case 2: return (gtc * 10 + bic) * 8 + (phi >> 5);
        case 3: return (gtc * 10 + bic) * 132 + (reg < 132 ? reg : 131);
        case 4: return (gtc * 10 + bic) * 8 + (bl < 7 ? bl : 7);
        case 5: return reg < 132 ? reg : 131;
        case 6: return phi >> 4;
        case 7: return (gtc * 10 + bic) * 8 + (bkc < 7 ? bkc : 7);
        case 8: return (gtc * 10 + bic) * 8 + (bdc < 7 ? bdc : 7);
        case 9: return (reg & 15) * 8 + (bkc < 7 ? bkc : 7);
        case 10: return (reg & 15) * 8 + (bdc < 7 ? bdc : 7);
        case 11: return bic * 8 + (phi >> 5);
        case 12: return bic * 8 + (bl < 7 ? bl : 7);
        case 13: return (gtc * 10 + bic) * 4 + (uint32_t)(pcls & 1) * 2 + (uint32_t)(cls & 1);
        case 14: return (phi >> 4) * 10 + bic;
        default: return 0;
    }
}

// opts: perbit (0/1), apm (0/1)
static double qq_mix2(uint32_t setmask, int blocks, double lr, int perbit, int apm) {
    Bits dot[2] = { bits_new(12, LIMIT), bits_new(12, LIMIT) };
    Bits canon[2] = { bits_new(1, LIMIT), bits_new(1, LIMIT) };
    Bits csame = bits_new(1, LIMIT);
    Tree lo[2] = { tree_new(256, 6, LIMIT), tree_new(256, 6, LIMIT) };
    int nm = 0; int mids[16]; int nctx[16];
    for (int j = 0; j < 16; j++) if (setmask & (1u << j)) {
        mids[nm] = j; nctx[nm] = model_nctx(j); nm++;
    }
    Tree hi[2][16];
    // weights: [sample][bitpos 0..8 or 0][model+1(bias)]
    double w[2][9][17];
    for (int s = 0; s < 2; s++) {
        for (int j = 0; j < nm; j++) hi[s][j] = tree_new(nctx[j], 8, LIMIT);
        for (int b = 0; b < 9; b++) for (int j = 0; j < 17; j++) w[s][b][j] = 0.0;
        // initialize model weights
        for (int b = 0; b < 9; b++) for (int j = 0; j < nm; j++) w[s][b][j] = 1.0 / (double)nm;
    }
    // APM: for each sample, bitpos, 33 quantized prob bins; counts p0/p1
    uint32_t apm_c[2][8][33][2];
    memset(apm_c, 0, sizeof(apm_c));
    double total = 0;
    int chunk = (N + blocks - 1) / blocks; if (chunk < 1) chunk = 1;
    uint32_t prev_hi[2] = {0,0};
    int prev_cls = 0;
    for (int i = 0; i < N; i++) {
        if (blocks > 1 && i > 0 && (i % chunk) == 0) {
            for (int s = 0; s < 2; s++) {
                memset(dot[s].counts, 0, sizeof(uint32_t)*12);
                memset(canon[s].counts, 0, sizeof(uint32_t));
                memset(lo[s].counts, 0, sizeof(uint32_t)*256*64);
                for (int j = 0; j < nm; j++) memset(hi[s][j].counts, 0, sizeof(uint32_t)*(size_t)nctx[j]*256);
                for (int b = 0; b < 9; b++) {
                    for (int j = 0; j < nm; j++) w[s][b][j] = 1.0 / (double)nm;
                    w[s][b][nm] = 0.0;
                }
                prev_hi[s] = 0;
            }
            memset(apm_c, 0, sizeof(apm_c));
            memset(csame.counts, 0, sizeof(uint32_t));
        }
        uint32_t reg = reg_a[i];
        int qqt = qqt_a[i], qqq = qqq_a[i];
        uint32_t bl = bucket_a[i];
        int cls = cls_a[i];
        // helper macro-ish inline blocks for each sample
        for (int s = 0; s < 2; s++) {
            int is0 = (s == 0);
            int val = is0 ? qqt : qqq;
            int other_present = is0 ? 0 : (qqt >= 0 ? 1 : 0);
            int other_same = is0 ? 0 : (qqt >= 0 && qqq == qqt ? 1 : 0);
            if (!is0 && other_present) {
                total += bits_enc(&csame, 0, other_same);
                if (other_same) continue;
            }
            int gt_dot = is0 ? (gtt_a[i] == 0 ? 1 : 0) : (gtq_a[i] == 0 ? 1 : 0);
            uint32_t bdc = is0 ? tbd_a[i] : bd_a[i];
            uint32_t dctx = (uint32_t)(gt_dot * 6 + (bdc < 5 ? bdc : 5));
            if (val < 0) {
                total += bits_enc(&dot[s], dctx, 1);
                continue;
            }
            total += bits_enc(&dot[s], dctx, 0);
            total += bits_enc(&canon[s], 0, 0);
            uint32_t gtc = is0 ? (gtt_a[i] < 6 ? gtt_a[i] : 6) : (gtq_a[i] < 6 ? gtq_a[i] : 6);
            uint32_t bic = is0 ? (tbi_a[i] < 9 ? tbi_a[i] : 9) : (bi_a[i] < 9 ? bi_a[i] : 9);
            uint32_t bkc = is0 ? tbk_a[i] : bk_a[i];
            uint32_t hi_v = (uint32_t)val >> 6, lo_v = (uint32_t)val & 63;
            uint32_t ctxs[16];
            for (int j = 0; j < nm; j++) ctxs[j] = model_ctx(mids[j], gtc, bic, bdc, bkc, reg, prev_hi[s], bl, prev_cls, cls);
            size_t bases[16]; uint32_t mms[16];
            for (int j = 0; j < nm; j++) { bases[j] = (size_t)ctxs[j] << 8; mms[j] = 1; }
            for (int b = 7; b >= 0; b--) {
                int bit = (hi_v >> b) & 1;
                int wp = perbit ? b : 0;
                double st[17];
                for (int j = 0; j < nm; j++) {
                    uint32_t p0 = model_prob(hi[s][j].counts[bases[j] + mms[j]]);
                    st[j] = STRETCH[p0];
                }
                st[nm] = 1.0;
                double ssum = 0;
                for (int j = 0; j <= nm; j++) ssum += w[s][wp][j] * st[j];
                uint32_t pm = squash(ssum);
                uint32_t pfinal = pm;
                int apm_bin = 0;
                if (apm) {
                    double pfrac = (double)pm / 4096.0; // 0..1
                    apm_bin = (int)(pfrac * 32.0); if (apm_bin < 0) apm_bin = 0; if (apm_bin > 32) apm_bin = 32;
                    uint32_t a0 = apm_c[s][b][apm_bin][0], a1 = apm_c[s][b][apm_bin][1];
                    uint32_t pa = (uint32_t)(((uint64_t)(2*a1+1) * RECIP[a0+a1] >> 12));
                    if (pa < 1) pa = 1; if (pa > 4095) pa = 4095;
                    // blend 3/4 apm + 1/4 raw
                    pfinal = (3*pa + pm) / 4;
                    if (pfinal < 1) pfinal = 1; if (pfinal > 4095) pfinal = 4095;
                }
                total += bit_cost(pfinal, bit);
                if (apm) {
                    // apm counts are for bit0 probability? store n0,n1 as 16-bit halves
                    uint32_t x = apm_c[s][b][apm_bin][0] | (apm_c[s][b][apm_bin][1] << 16);
                    model_update(&x, bit, 1024);
                    apm_c[s][b][apm_bin][0] = x & 0xFFFF; apm_c[s][b][apm_bin][1] = x >> 16;
                }
                double y = bit == 0 ? 1.0 : 0.0;
                double err = y - (double)pm / 4096.0;
                for (int j = 0; j <= nm; j++) w[s][wp][j] += lr * err * st[j];
                for (int j = 0; j < nm; j++) {
                    model_update(&hi[s][j].counts[bases[j] + mms[j]], bit, LIMIT);
                    mms[j] = (mms[j] << 1) | (uint32_t)bit;
                }
            }
            total += tree_enc(&lo[s], hi_v, lo_v);
            prev_hi[s] = hi_v;
        }
        prev_cls = cls;
    }
    for (int s = 0; s < 2; s++) { bits_free(&dot[s]); bits_free(&canon[s]); tree_free(&lo[s]); for (int j = 0; j < nm; j++) tree_free(&hi[s][j]); }
    bits_free(&csame);
    return total;
}

// ---------- POS VCF3 emulation ----------
static double pos_v3(int start, int end, int blocks) {
    Tree bucket_t = tree_new(256, 7, LIMIT);
    Bits extra_b = bits_new(32*32, LIMIT);
    double total = 0;
    int chunk = (end - start + blocks - 1) / blocks;
    if (chunk < 1) chunk = 1;
    int prev_chrom = -1; int64_t prev_pos = 0; uint32_t prev_bucket = 0; uint32_t prev_conf = 0;
    uint32_t hist[4] = {0,0,0,0}; uint32_t hist_n = 0;
    for (int i = start; i < end; i++) {
        if (blocks > 1 && i > start && ((i - start) % chunk) == 0) {
            memset(bucket_t.counts, 0, sizeof(uint32_t)*(size_t)256*128);
            memset(extra_b.counts, 0, sizeof(uint32_t)*1024);
            prev_chrom = -1; prev_pos = 0; prev_bucket = 0; prev_conf = 0;
            hist[0]=hist[1]=hist[2]=hist[3]=0; hist_n = 0;
        }
        int chrom = chrom_a[i];
        if (chrom != prev_chrom) {
            prev_pos = 0;
            prev_conf = 0;
            hist[0]=hist[1]=hist[2]=hist[3]=0; hist_n = 0;
            prev_chrom = chrom;
        }
        int64_t pos = pos_a[i];
        int64_t delta = pos - prev_pos;
        prev_pos = pos;
        uint64_t u = delta >= 0 ? (uint64_t)(delta * 2) : (uint64_t)(-delta * 2 - 1);
        uint32_t bucket = u == 0 ? 0 : (uint32_t)(64 - __builtin_clzll(u));
        uint64_t hsum = (uint64_t)hist[0]+hist[1]+hist[2]+hist[3];
        uint64_t hdiv = hist_n == 0 ? 1 : hist_n;
        uint32_t avg = (uint32_t)(hsum / hdiv); if (avg > 15) avg = 15;
        uint32_t pctx = ((prev_bucket < 7 ? prev_bucket : 7) * 16 + avg) * 2 + prev_conf;
        total += tree_enc(&bucket_t, pctx, bucket);
        if (bucket >= 2) {
            uint64_t extra = u - (1ull << (bucket - 1));
            uint32_t eb = bucket - 1;
            for (uint32_t j = 0; j < eb; j++) {
                int bit = (int)((extra >> (eb - 1 - j)) & 1);
                uint32_t ectx = (bucket < 31 ? bucket : 31) * 32 + (j < 31 ? j : 31);
                total += bits_enc(&extra_b, ectx, bit);
            }
        }
        prev_bucket = bucket;
        hist[0]=hist[1]; hist[1]=hist[2]; hist[2]=hist[3]; hist[3]=bucket;
        if (hist_n < 4) hist_n++;
        prev_conf = regconf_a[i];
    }
    tree_free(&bucket_t); bits_free(&extra_b);
    return total;
}

// ---------- REGIONS VCF3 emulation (dict tree; ignores new-string StrModel cost) ----------
static double regions_v3(int start, int end, int blocks) {
    Tree t = tree_new(512, 8, LIMIT);
    Bits newb = bits_new(1, LIMIT);
    double total = 0;
    int chunk = (end - start + blocks - 1) / blocks;
    if (chunk < 1) chunk = 1;
    uint32_t prev_id = 0; // Col.prev starts 0
    int prev_chrom = -1; int64_t prev_pos = 0; uint32_t prev_bucket = 0; uint32_t prev_conf = 0;
    uint32_t hist[4] = {0,0,0,0}; uint32_t hist_n = 0;
    int max_id = 0; int dict_len = 0;
    for (int i = start; i < end; i++) {
        if (blocks > 1 && i > start && ((i - start) % chunk) == 0) {
            memset(t.counts, 0, sizeof(uint32_t)*(size_t)512*256);
            memset(newb.counts, 0, sizeof(uint32_t));
            prev_id = 0; max_id = 0; dict_len = 0;
            prev_chrom = -1; prev_pos = 0; prev_bucket = 0; prev_conf = 0;
            hist[0]=hist[1]=hist[2]=hist[3]=0; hist_n = 0;
        }
        int chrom = chrom_a[i];
        if (chrom != prev_chrom) { prev_pos = 0; prev_conf = 0; hist[0]=hist[1]=hist[2]=hist[3]=0; hist_n=0; prev_chrom = chrom; }
        int64_t pos = pos_a[i]; int64_t delta = pos - prev_pos; prev_pos = pos;
        uint64_t u = delta >= 0 ? (uint64_t)(delta*2) : (uint64_t)(-delta*2-1);
        uint32_t bucket = u == 0 ? 0 : (uint32_t)(64 - __builtin_clzll(u));
        prev_bucket = bucket;
        uint32_t is_snp = cls_a[i] == 0 ? 1 : 0;
        uint32_t ctx = (((prev_id & 15) * 2 + is_snp) * 16) + (prev_bucket < 15 ? prev_bucket : 15);
        uint32_t rid = reg_a[i];
        // first encounter order maps rid==dict index in our extraction
        if ((int)rid >= dict_len) {
            // new value (dict not full)
            total += bits_enc(&newb, 0, 1);
            if (dict_len < 255) dict_len++;
            prev_id = rid;
        } else {
            total += bits_enc(&newb, 0, 0);
            total += tree_enc(&t, ctx, rid);
            prev_id = rid;
        }
        prev_conf = regconf_a[i];
    }
    tree_free(&t); bits_free(&newb);
    return total;
}

int main(int argc, char **argv) {
    init_recip();
    if (argc < 3) { fprintf(stderr, "usage: sim <bin> <qq|pos|regions> [blocks]\n"); return 1; }
    load_bin(argv[1]);
    int blocks = argc > 3 ? atoi(argv[3]) : 1;
    const char *what = argv[2];
    double bits = 0;
    if (!strcmp(what, "qq")) bits = qq_v3(0, N, blocks);
    else if (!strcmp(what, "pos")) bits = pos_v3(0, N, blocks);
    else if (!strcmp(what, "regions")) bits = regions_v3(0, N, blocks);
    else if (!strncmp(what, "qqv", 3)) bits = qq_variant(atoi(what + 3), blocks);
    else if (!strncmp(what, "qqmix", 5)) { init_mix_tables(); uint32_t mask = (uint32_t)strtoul(what + 5, NULL, 0); double lr = argc > 4 ? atof(argv[4]) : 0.002; int perbit = argc > 5 ? atoi(argv[5]) : 0; int apm = argc > 6 ? atoi(argv[6]) : 0; bits = qq_mix2(mask, blocks, lr, perbit, apm); }
    else if (!strncmp(what, "regv", 4)) bits = regions_variant(atoi(what + 4), blocks);
    else { fprintf(stderr, "unknown\n"); return 1; }
    printf("%s blocks=%d bits=%.1f bytes=%.0f bits/rec=%.4f\n", what, blocks, bits, bits/8.0, bits/N);
    return 0;
}
