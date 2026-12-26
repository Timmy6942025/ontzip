// Signal F block-level codec size estimator: 16-block container simulation with
// predictor/context/alphabet/precision/table-encoding variants.
// Build: clang -O3 -fwrapv -o blocks blocks.c -lm
#include "common.h"

#define RBASE 8192
#define RRANGE 16385
#define BLOCK_SIZE 8388608ULL

typedef struct {
    int tmul;        // 99 baseline
    int rnum;        // 3 baseline
    int gain_scale;  // 100 baseline
    int reset_w;     // 128 baseline
    int one_state;   // 0 baseline
    int ar1;         // 0 baseline, else a/256
    int ctx_mode;    // 0 baseline 156, 1 prevsign 156, 2 stepmag compact 180, 3 stepmag+prevsign 180, 4 stepmag2 156
    int alpha;       // 0 baseline 144, 1 finer small 144, 2 finer 160
    int prec;        // 12 baseline
    int table_v2;    // 0 current, 1 compact
    int per_read_tmul; // 0 off, 1 on (2 bits/read)
} Variant;

typedef struct {
    int sym;
    int eb;
    uint32_t ev;
} SymPack;

static inline SymPack sym_pack(int32_t ri, int alpha) {
    SymPack sp;
    int32_t a = ri < 0 ? -ri : ri;
    uint32_t neg = ri < 0 ? 1 : 0;
    if (alpha == 0) {
        if (a <= 3) {
            sp.sym = a == 0 ? 0 : (int)(1 + (a - 1) * 2 + neg);
            sp.eb = 0; sp.ev = 0;
        } else if (a < 28) {
            uint32_t d = (uint32_t)(a - 4);
            sp.sym = (int)(7 + (d >> 1) * 2 + neg); sp.eb = 1; sp.ev = d & 1;
        } else if (a < 60) {
            uint32_t d = (uint32_t)(a - 28);
            sp.sym = (int)(31 + (d >> 2) * 2 + neg); sp.eb = 2; sp.ev = d & 3;
        } else if (a < 124) {
            uint32_t d = (uint32_t)(a - 60);
            sp.sym = (int)(47 + (d >> 3) * 2 + neg); sp.eb = 3; sp.ev = d & 7;
        } else if (a < 252) {
            uint32_t d = (uint32_t)(a - 124);
            sp.sym = (int)(63 + (d >> 4) * 2 + neg); sp.eb = 4; sp.ev = d & 15;
        } else if (a < 508) {
            uint32_t d = (uint32_t)(a - 252);
            sp.sym = (int)(79 + (d >> 5) * 2 + neg); sp.eb = 5; sp.ev = d & 31;
        } else if (a < 1020) {
            uint32_t d = (uint32_t)(a - 508);
            sp.sym = (int)(95 + (d >> 6) * 2 + neg); sp.eb = 6; sp.ev = d & 63;
        } else if (a < 2044) {
            uint32_t d = (uint32_t)(a - 1020);
            sp.sym = (int)(111 + (d >> 7) * 2 + neg); sp.eb = 7; sp.ev = d & 127;
        } else if (a < 4092) {
            uint32_t d = (uint32_t)(a - 2044);
            sp.sym = (int)(127 + (d >> 8) * 2 + neg); sp.eb = 8; sp.ev = d & 255;
        } else {
            sp.sym = 143; sp.eb = 32; sp.ev = (uint32_t)ri;
        }
    } else if (alpha == 1) {
        // 0..7 direct (15), 8..23 step2 (16), 24..55 step4 (16), 56..119 step8 (16),
        // 120..247 step16 (16), 248..503 step32 (16), 504..1015 step64 (16),
        // 1016..2039 step128 (16), 2040..4087 step256 (16), escape = 144
        if (a <= 7) {
            sp.sym = a == 0 ? 0 : (int)(1 + (a - 1) * 2 + neg);
            sp.eb = 0; sp.ev = 0;
        } else if (a < 24) {
            uint32_t d = (uint32_t)(a - 8);
            sp.sym = (int)(15 + (d >> 1) * 2 + neg); sp.eb = 1; sp.ev = d & 1;
        } else if (a < 56) {
            uint32_t d = (uint32_t)(a - 24);
            sp.sym = (int)(31 + (d >> 2) * 2 + neg); sp.eb = 2; sp.ev = d & 3;
        } else if (a < 120) {
            uint32_t d = (uint32_t)(a - 56);
            sp.sym = (int)(47 + (d >> 3) * 2 + neg); sp.eb = 3; sp.ev = d & 7;
        } else if (a < 248) {
            uint32_t d = (uint32_t)(a - 120);
            sp.sym = (int)(63 + (d >> 4) * 2 + neg); sp.eb = 4; sp.ev = d & 15;
        } else if (a < 504) {
            uint32_t d = (uint32_t)(a - 248);
            sp.sym = (int)(79 + (d >> 5) * 2 + neg); sp.eb = 5; sp.ev = d & 31;
        } else if (a < 1016) {
            uint32_t d = (uint32_t)(a - 504);
            sp.sym = (int)(95 + (d >> 6) * 2 + neg); sp.eb = 6; sp.ev = d & 63;
        } else if (a < 2040) {
            uint32_t d = (uint32_t)(a - 1016);
            sp.sym = (int)(111 + (d >> 7) * 2 + neg); sp.eb = 7; sp.ev = d & 127;
        } else if (a < 4088) {
            uint32_t d = (uint32_t)(a - 2040);
            sp.sym = (int)(127 + (d >> 8) * 2 + neg); sp.eb = 8; sp.ev = d & 255;
        } else {
            sp.sym = 143; sp.eb = 32; sp.ev = (uint32_t)ri;
        }
    } else {
        // alpha 2: like alpha 1 plus 4088..8183 step512 (16) -> 160 symbols
        if (a <= 7) {
            sp.sym = a == 0 ? 0 : (int)(1 + (a - 1) * 2 + neg);
            sp.eb = 0; sp.ev = 0;
        } else if (a < 24) {
            uint32_t d = (uint32_t)(a - 8);
            sp.sym = (int)(15 + (d >> 1) * 2 + neg); sp.eb = 1; sp.ev = d & 1;
        } else if (a < 56) {
            uint32_t d = (uint32_t)(a - 24);
            sp.sym = (int)(31 + (d >> 2) * 2 + neg); sp.eb = 2; sp.ev = d & 3;
        } else if (a < 120) {
            uint32_t d = (uint32_t)(a - 56);
            sp.sym = (int)(47 + (d >> 3) * 2 + neg); sp.eb = 3; sp.ev = d & 7;
        } else if (a < 248) {
            uint32_t d = (uint32_t)(a - 120);
            sp.sym = (int)(63 + (d >> 4) * 2 + neg); sp.eb = 4; sp.ev = d & 15;
        } else if (a < 504) {
            uint32_t d = (uint32_t)(a - 248);
            sp.sym = (int)(79 + (d >> 5) * 2 + neg); sp.eb = 5; sp.ev = d & 31;
        } else if (a < 1016) {
            uint32_t d = (uint32_t)(a - 504);
            sp.sym = (int)(95 + (d >> 6) * 2 + neg); sp.eb = 6; sp.ev = d & 63;
        } else if (a < 2040) {
            uint32_t d = (uint32_t)(a - 1016);
            sp.sym = (int)(111 + (d >> 7) * 2 + neg); sp.eb = 7; sp.ev = d & 127;
        } else if (a < 4088) {
            uint32_t d = (uint32_t)(a - 2040);
            sp.sym = (int)(127 + (d >> 8) * 2 + neg); sp.eb = 8; sp.ev = d & 255;
        } else if (a < 8184) {
            uint32_t d = (uint32_t)(a - 4088);
            sp.sym = (int)(143 + (d >> 9) * 2 + neg); sp.eb = 9; sp.ev = d & 511;
        } else {
            sp.sym = 159; sp.eb = 32; sp.ev = (uint32_t)ri;
        }
    }
    return sp;
}

static int alpha_nsym(int alpha) { return alpha == 2 ? 160 : 144; }

static inline int ctx_variant(uint32_t age, int32_t level, int32_t mean16, int32_t prev, int32_t stepsign,
                              int32_t inv_std, int32_t stepmag, int prevsign_nr, int mode) {
    int64_t d = (int64_t)((level >> 8) - mean16);
    int64_t dn = (d * 16 * (int64_t)inv_std) >> 20;
    int64_t dnc = dn < -17 ? -17 : dn > 16 ? 16 : dn;
    uint64_t lv = LVL_TAB[(dnc + 17) & 63];
    int sign = stepsign < 0 ? 1 : 0;
    int ps = prev < 0 ? 1 : 0;
    uint64_t base;
    if (mode == 0) {
        if (age < 2) base = (uint64_t)age * 6 + lv;
        else if (age < 4) base = 12 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 18 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + sign);
    } else if (mode == 1) { // prev sign instead of step sign
        if (age < 2) base = (uint64_t)age * 6 + lv;
        else if (age < 4) base = 12 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 18 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + ps);
    } else if (mode == 2) { // stepmag 2 buckets at age 0/1, no ao at age>=4: 180 ctx
        int sm2 = stepmag < 32 ? 0 : 1;
        if (age < 2) base = ((uint64_t)age * 2 + sm2) * 6 + lv;
        else if (age < 4) base = 24 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 30 + mag * 6 + lv;
        }
        return (int)(base * 2 + sign);
    } else if (mode == 3) { // stepmag 2 buckets at age 0/1 + prev sign: 180 ctx
        int sm2 = stepmag < 32 ? 0 : 1;
        if (age < 2) base = ((uint64_t)age * 2 + sm2) * 6 + lv;
        else if (age < 4) base = 24 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 30 + mag * 6 + lv;
        }
        return (int)(base * 2 + ps);
    } else if (mode == 4) { // stepmag 4 buckets at age 0/1, drop ao at age>=4: 168 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + mag * 6 + lv;
        }
        return (int)(base * 2 + sign);
    } else if (mode == 5) { // stepmag4 + ao: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + sign);
    } else if (mode == 6) { // stepmag2 + ao: 180 ctx
        int sm2 = stepmag < 32 ? 0 : 1;
        if (age < 2) base = ((uint64_t)age * 2 + sm2) * 6 + lv;
        else if (age < 4) base = 24 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 30 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + sign);
    } else if (mode == 7) { // stepmag4 + act2@age>=4 no ao: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int ab2 = prev < 16 ? 0 : 1; // placeholder replaced below
        (void)ab2;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + mag * 6 + lv;
        }
        return (int)(base * 2 + sign);
    } else if (mode == 8) { // stepmag4 + prevsign_nr: 168 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + mag * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 9) { // baseline with prevsign_nr instead of stepsign: 156 ctx
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = (uint64_t)age * 6 + lv;
        else if (age < 4) base = 12 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 18 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 10) { // stepmag4 + finer mag 8 levels at age>=4 no ao: 204 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            int mb = ac < 4 ? 0 : ac < 8 ? 1 : ac < 12 ? 2 : ac < 16 ? 3 : ac < 24 ? 4 : ac < 32 ? 5 : ac < 48 ? 6 : 7;
            base = 54 + mb * 6 + lv;
        }
        return (int)(base * 2 + sign);
    } else if (mode == 11) { // stepmag4 + ao + prevsign_nr: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 12) { // stepmag4 + prevsign_nr + age 2/3 split: 180 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age == 2) base = 48 + lv;
        else if (age == 3) base = 54 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 60 + mag * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 13) { // stepmag4 + prevsign_nr + act2@age>=4: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        int ab2 = prev < 16 ? 0 : 1;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + (ab2 * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 14) { // stepmag4 + prevsign_nr + mag6@age>=4: 180 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            int mb = ac < 4 ? 0 : ac < 8 ? 1 : ac < 12 ? 2 : ac < 16 ? 3 : ac < 24 ? 4 : 5;
            base = 54 + mb * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 15) { // stepmag4 + prevsign_nr + lv8@age>=4: 188 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        int64_t d = (int64_t)((level >> 8) - mean16);
        int64_t dn = (d * 16 * (int64_t)inv_std) >> 20;
        int l8 = dn < -24 ? 0 : dn < -12 ? 1 : dn < -5 ? 2 : dn < 0 ? 3 : dn < 5 ? 4 : dn < 12 ? 5 : dn < 24 ? 6 : 7;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + mag * 8 + l8;
        }
        return (int)(base * 2 + psn);
    } else { // mode 16: stepmag4 + prevsign_nr + sigma2@age>=4: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        int sb2 = (stepmag >= 0 && prev < 0) ? 0 : 0;
        (void)sb2;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + mag * 6 + lv;
        }
        return (int)(base * 2 + psn);
    }
}

static int ctx_nctx(int mode) {
    switch (mode) {
        case 0: case 1: case 9: return 156;
        case 2: case 3: case 6: return 180;
        case 4: case 8: return 168;
        case 5: case 7: case 11: case 13: case 16: return 228;
        case 10: return 204;
        case 12: case 14: return 180;
        case 15: return 188;
        default: return 156;
    }
}

typedef struct {
    double payload_bits;
    double extra_bits;
    double table_cur;
    double table_v2;
    double meta_bytes;
    uint64_t n_samples;
    uint64_t n_reads;
    double freq_entries;
    double freq_h0_bits;
    double gr_bits[7];
    double bm_dict_bytes;
    double bm_xor_bytes;
    double bm_raw_bytes;
    double active_ctx;
    double freq_cur_bytes;
} BlockTotal;

static void eval_variant(const Corpus *c, const Variant *v, const char *name) {
    int nctx = ctx_nctx(v->ctx_mode);
    int nsym = alpha_nsym(v->alpha);
    int prec = v->prec;
    uint64_t T = 1ULL << prec;
    // split reads into blocks by 8 MiB raw record boundary
    int blk_start[64], blk_end[64], nblk = 0;
    {
        uint64_t acc = 0;
        int start = 0;
        for (int r = 0; r < c->n_reads; r++) {
            uint64_t rb = 54 + (uint64_t)c->n[r] * 2 + (r == 0 ? 16 : 0);
            acc += rb;
            if (acc >= BLOCK_SIZE) {
                blk_start[nblk] = start;
                blk_end[nblk] = r + 1;
                nblk++;
                start = r + 1;
                acc = 0;
            }
        }
        if (start < c->n_reads) {
            blk_start[nblk] = start;
            blk_end[nblk] = c->n_reads;
            nblk++;
        }
    }
    BlockTotal tot;
    memset(&tot, 0, sizeof(tot));
    uint32_t *counts = calloc((size_t)nctx * nsym, sizeof(uint32_t));
    uint16_t *freq = calloc((size_t)nctx * nsym, sizeof(uint16_t));
    uint32_t *cnt_prev = calloc((size_t)nctx * nsym, sizeof(uint32_t));
    for (int b = 0; b < nblk; b++) {
        memset(counts, 0, sizeof(uint32_t) * (size_t)nctx * nsym);
        uint64_t extra = 0;
        uint64_t nsamp = 0;
        for (int r = blk_start[b]; r < blk_end[b]; r++) {
            uint32_t n = c->n[r];
            nsamp += n;
            tot.n_reads++;
            if (n == 0) continue;
            const int16_t *s = c->sig[r];
            PredA p;
            predA_init(&p, s, n);
            p.T = (p.sigq * v->tmul + 80) / 160;
            int32_t ramp0 = (p.sigq * v->rnum + 5) / 10;
            p.ramp = ramp0 < 1 ? 1 : ramp0;
            p.inv_ramp = 32768 / p.ramp;
            p.t_lo = p.T - p.ramp;
            p.t_hi = p.T + p.ramp;
            int32_t stepmag = 0;
            int32_t prev_ri = 0;
            int32_t prevsign_nr = 0;
            if (v->per_read_tmul) {
                int tms[4] = {100, 105, 110, 115};
                double bestc = 1e30;
                int bestt = v->tmul;
                for (int ti = 0; ti < 4; ti++) {
                    PredA q;
                    predA_init(&q, s, n);
                    q.T = (q.sigq * tms[ti] + 80) / 160;
                    int32_t r0 = (q.sigq * v->rnum + 5) / 10;
                    q.ramp = r0 < 1 ? 1 : r0;
                    q.inv_ramp = 32768 / q.ramp;
                    q.t_lo = q.T - q.ramp;
                    q.t_hi = q.T + q.ramp;
                    double cost = 0;
                    for (uint32_t i = 1; i < n; i++) {
                        int32_t rr = predA_step(&q, s[i]);
                        int32_t aa = rr < 0 ? -rr : rr;
                        cost += log2(1.0 + (double)aa);
                    }
                    if (cost < bestc) { bestc = cost; bestt = tms[ti]; }
                }
                p.T = (p.sigq * bestt + 80) / 160;
                p.t_lo = p.T - p.ramp;
                p.t_hi = p.T + p.ramp;
            }
            for (uint32_t i = 1; i < n; i++) {
                int32_t x = s[i];
                int32_t ctx;
                int32_t ri;
                if (v->ar1 == 0) {
                    ctx = ctx_variant(p.age, p.level, p.mean16, p.prev, p.stepsign, p.inv_std, stepmag, prevsign_nr, v->ctx_mode);
                    // inline predA_step with variant params
                    int32_t pred = p.level + p.slope;
                    int32_t rr = (x << 8) - pred;
                    ri = (rr + 128) >> 8;
                    int32_t a = ri < 0 ? -ri : ri;
                    int32_t w0 = ((a - p.t_lo) * p.inv_ramp) >> 8;
                    int32_t w1 = a <= p.t_lo ? 0 : w0;
                    int32_t w = a >= p.t_hi ? 256 : w1;
                    uint32_t ag32 = p.age < 63 ? p.age : 63;
                    uint64_t g = GAINS[ag32 & 63];
                    int32_t k0 = (int32_t)(g & 4294967295ULL);
                    int32_t k1 = (int32_t)(g >> 32);
                    k0 = (int32_t)(((int64_t)k0 * v->gain_scale) / 100);
                    k1 = (int32_t)(((int64_t)k1 * v->gain_scale) / 100);
                    if (v->one_state) k1 = 0;
                    int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
                    int32_t slp_u = p.slope + (int32_t)(((int64_t)ri * (int64_t)k1) >> 8);
                    p.level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
                    p.slope = slp_u - ((w * slp_u) >> 8);
                    int reset = w > v->reset_w;
                    p.age = reset ? 0 : p.age + 1;
                    p.prev = reset ? 0 : ri;
                    p.stepsign = reset ? (ri < 0 ? -1 : 1) : p.stepsign;
                    if (reset) stepmag = a;
                    prevsign_nr = ri < 0 ? -1 : ri > 0 ? 1 : 0;
                } else {
                    ctx = ctx_variant(p.age, p.level, p.mean16, p.prev, p.stepsign, p.inv_std, stepmag, prevsign_nr, v->ctx_mode);
                    int32_t rk = predA_step(&p, x);
                    ri = rk - (int32_t)(((int64_t)prev_ri * v->ar1) >> 8);
                    prev_ri = rk;
                    if (p.age == 0) stepmag = rk < 0 ? -rk : rk;
                    prevsign_nr = rk < 0 ? -1 : rk > 0 ? 1 : 0;
                }
                SymPack sp = sym_pack(ri, v->alpha);
                counts[(size_t)ctx * nsym + sp.sym]++;
                extra += (uint64_t)sp.eb;
            }
        }
        // quantize frequencies
        memset(freq, 0, sizeof(uint16_t) * (size_t)nctx * nsym);
        for (int c = 0; c < nctx; c++) {
            uint64_t total = 0;
            int nz = 0;
            for (int s = 0; s < nsym; s++) { uint32_t cnt = counts[(size_t)c * nsym + s]; if (cnt) { total += cnt; nz++; } }
            if (!total) continue;
            uint64_t R = T - (uint64_t)nz, sum = 0;
            uint64_t *rem = calloc(nsym, sizeof(uint64_t));
            for (int s = 0; s < nsym; s++) {
                uint32_t cnt = counts[(size_t)c * nsym + s];
                if (cnt) {
                    uint64_t prod = (uint64_t)cnt * R;
                    uint64_t fl = prod / total;
                    freq[(size_t)c * nsym + s] = (uint16_t)(1 + fl);
                    rem[s] = prod - fl * total;
                    sum += 1 + fl;
                }
            }
            uint64_t left = T - sum;
            while (left > 0) {
                int best = -1; uint64_t bv = 0;
                for (int s = 0; s < nsym; s++) if (counts[(size_t)c * nsym + s] && rem[s] > bv) { bv = rem[s]; best = s; }
                if (best < 0) break;
                freq[(size_t)c * nsym + best]++;
                rem[best] = 0;
                left--;
            }
            free(rem);
        }
        // payload bits
        double pbits = 0;
        for (int c = 0; c < nctx; c++) {
            for (int s = 0; s < nsym; s++) {
                uint32_t cnt = counts[(size_t)c * nsym + s];
                if (cnt) pbits += (double)cnt * (-log2((double)freq[(size_t)c * nsym + s] / (double)T));
            }
        }
        // table bytes current
        double tcur = 0, tv2 = 0, tv2_bm = 0, tv2_fr = 0;
        uint8_t prev_bm[32]; memset(prev_bm, 0, sizeof(prev_bm));
        uint16_t prev_freq[256]; memset(prev_freq, 0, sizeof(prev_freq));
        int bm_bytes = (nsym + 7) / 8;
        for (int c = 0; c < nctx; c++) {
            int active = 0;
            for (int s = 0; s < nsym; s++) if (freq[(size_t)c * nsym + s]) { active = 1; break; }
            if (!active) continue;
            uint8_t bm[32]; memset(bm, 0, sizeof(bm));
            for (int s = 0; s < nsym; s++) if (freq[(size_t)c * nsym + s]) bm[s >> 3] |= (uint8_t)(1 << (s & 7));
            tcur += bm_bytes;
            // v2 bitmap: xor with prev
            int k = 0;
            for (int i = 0; i < bm_bytes; i++) if ((bm[i] ^ prev_bm[i]) != 0) k++;
            if (k <= 8) { tv2 += 1 + 2 * k; tv2_bm += 1 + 2 * k; }
            else { tv2 += 1 + bm_bytes; tv2_bm += 1 + bm_bytes; }
            for (int s = 0; s < nsym; s++) {
                uint16_t f = freq[(size_t)c * nsym + s];
                if (!f) continue;
                tcur += f >= 255 ? 3 : 1;
                int df = (int)f - (int)prev_freq[s];
                int zz = df >= 0 ? df * 2 : -df * 2 - 1;
                { int nb = zz < 128 ? 1 : zz < 16384 ? 2 : 3; tv2 += nb; tv2_fr += nb; }
            }
            memcpy(prev_bm, bm, bm_bytes);
            for (int s = 0; s < nsym; s++) prev_freq[s] = freq[(size_t)c * nsym + s];
        }
        // table stats
        {
            uint32_t fh[16385]; memset(fh, 0, sizeof(fh));
            uint64_t nent = 0;
            double gr[7]; for (int k = 0; k < 7; k++) gr[k] = 0;
            uint8_t dict[64][32]; int ndict = 0;
            int active = 0;
            double fcur = 0;
            for (int c = 0; c < nctx; c++) {
                int any = 0;
                for (int s = 0; s < nsym; s++) if (freq[(size_t)c * nsym + s]) { any = 1; break; }
                if (!any) continue;
                active++;
                uint8_t bm[32]; memset(bm, 0, sizeof(bm));
                for (int s = 0; s < nsym; s++) if (freq[(size_t)c * nsym + s]) bm[s >> 3] |= (uint8_t)(1 << (s & 7));
                int found = 0;
                for (int d = 0; d < ndict; d++) if (memcmp(dict[d], bm, bm_bytes) == 0) { found = 1; break; }
                if (!found && ndict < 64) memcpy(dict[ndict++], bm, bm_bytes);
                for (int s = 0; s < nsym; s++) {
                    uint16_t f = freq[(size_t)c * nsym + s];
                    if (!f) continue;
                    nent++;
                    fh[f < 16384 ? f : 16384]++;
                    fcur += f >= 255 ? 3 : 1;
                    for (int k = 0; k < 7; k++) {
                        uint32_t q = (uint32_t)f >> k;
                        if (q >= 32) gr[k] += 32 + 1 + 12;
                        else gr[k] += q + 1 + k;
                    }
                }
            }
            double h0 = entropy_counts(fh, 16385, nent);
            tot.freq_entries += (double)nent;
            tot.freq_h0_bits += h0 * (double)nent;
            for (int k = 0; k < 7; k++) tot.gr_bits[k] += gr[k];
            tot.bm_dict_bytes += (double)ndict * bm_bytes + (double)active * 1.0;
            tot.bm_xor_bytes += tv2_bm;
            tot.bm_raw_bytes += (double)active * bm_bytes;
            tot.active_ctx += (double)active;
            tot.freq_cur_bytes += fcur;
        }
        tot.payload_bits += pbits;
        tot.extra_bits += (double)extra;
        tot.table_cur += tcur;
        tot.table_v2 += tv2;
        if (b == 0) printf("  [block0 table: cur=%.0f v2=%.0f (bm=%.0f fr=%.0f)]\n", tcur, tv2, tv2_bm, tv2_fr);
        tot.meta_bytes += 70 + 61.0 * (double)(blk_end[b] - blk_start[b]);
        tot.n_samples += nsamp;
    }
    double payload = (tot.payload_bits + tot.extra_bits) / 8.0;
    double est_cur = payload + tot.table_cur + tot.meta_bytes;
    double est_v2 = payload + tot.table_v2 + tot.meta_bytes;
    printf("%-46s blocks=%d payload=%.0f table_cur=%.0f table_v2=%.0f meta=%.0f | est_cur=%.0f est_v2=%.0f (%.4f b/s)\n",
           name, nblk, payload, tot.table_cur, tot.table_v2, tot.meta_bytes, est_cur, est_v2,
           est_v2 * 8.0 / (double)tot.n_samples);
    if (1) {
        double h0bytes = tot.freq_h0_bits / 8.0;
        printf("   table stats: active_ctx=%.0f freq_entries=%.0f freq_cur=%.0f B H0(freq)=%.0f B (%.2f b/entry) GR:",
               tot.active_ctx, tot.freq_entries, tot.freq_cur_bytes, h0bytes, tot.freq_h0_bits / tot.freq_entries);
        for (int k = 1; k <= 5; k++) printf(" k%d=%.0f", k, tot.gr_bits[k] / 8.0);
        printf(" | bm_raw=%.0f bm_xor=%.0f bm_dict=%.0f | est_h0=%.0f est_gr5=%.0f est_dict=%.0f\n",
               tot.bm_raw_bytes, tot.bm_xor_bytes, tot.bm_dict_bytes,
               payload + h0bytes + tot.bm_dict_bytes + tot.meta_bytes,
               payload + tot.gr_bits[5] / 8.0 + tot.bm_xor_bytes + tot.meta_bytes,
               payload + tot.freq_cur_bytes + tot.bm_dict_bytes + tot.meta_bytes);
    }
    free(counts); free(freq); free(cnt_prev);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_ontr(path);
    printf("corpus: reads=%d samples=%llu\n", c.n_reads, (unsigned long long)c.total_samples);
    Variant base = {99, 3, 100, 128, 0, 0, 0, 0, 12, 0};
    eval_variant(&c, &base, "baseline (156 ctx, alpha0, prec12)");
    Variant v;
    v = base; v.ctx_mode = 1; eval_variant(&c, &v, "ctx prevsign (156)");
    v = base; v.ctx_mode = 2; eval_variant(&c, &v, "ctx stepmag2 no-ao (180)");
    v = base; v.ctx_mode = 3; eval_variant(&c, &v, "ctx stepmag2+prevsign no-ao (180)");
    v = base; v.ctx_mode = 4; eval_variant(&c, &v, "ctx stepmag4 no-ao (168)");
    v = base; v.alpha = 1; eval_variant(&c, &v, "alpha1 finer small (144)");
    v = base; v.alpha = 2; eval_variant(&c, &v, "alpha2 finer small+ (160)");
    v = base; v.prec = 13; eval_variant(&c, &v, "prec13");
    v = base; v.prec = 14; eval_variant(&c, &v, "prec14");
    v = base; v.tmul = 105; eval_variant(&c, &v, "tmul=105");
    v = base; v.tmul = 110; eval_variant(&c, &v, "tmul=110");
    v = base; v.one_state = 1; eval_variant(&c, &v, "one_state");
    v = base; v.reset_w = 96; eval_variant(&c, &v, "reset_w=96");
    v = base; v.ar1 = 16; eval_variant(&c, &v, "AR1 a=16/256");
    v = base; v.ar1 = 24; eval_variant(&c, &v, "AR1 a=24/256");
    // combos
    v = base; v.ctx_mode = 1; v.tmul = 105; v.one_state = 1; v.reset_w = 96;
    eval_variant(&c, &v, "combo: prevsign+tmul105+1state+rw96");
    v = base; v.ctx_mode = 1; v.tmul = 105; v.one_state = 1; v.reset_w = 96; v.alpha = 1;
    eval_variant(&c, &v, "combo + alpha1");
    v = base; v.ctx_mode = 1; v.tmul = 105; v.one_state = 1; v.reset_w = 96; v.alpha = 1; v.ar1 = 16;
    eval_variant(&c, &v, "combo + alpha1 + AR1");
    v = base; v.ctx_mode = 1; v.tmul = 105; v.one_state = 1; v.reset_w = 96; v.alpha = 1; v.prec = 13;
    eval_variant(&c, &v, "combo + alpha1 + prec13");
    v = base; v.ctx_mode = 5; eval_variant(&c, &v, "ctx stepmag4+ao (228)");
    v = base; v.ctx_mode = 6; eval_variant(&c, &v, "ctx stepmag2+ao (180)");
    v = base; v.ctx_mode = 8; eval_variant(&c, &v, "ctx stepmag4+prevsign_nr (168)");
    v = base; v.ctx_mode = 9; eval_variant(&c, &v, "ctx prevsign_nr (156)");
    v = base; v.ctx_mode = 10; eval_variant(&c, &v, "ctx stepmag4+mag8 no-ao (204)");
    v = base; v.ctx_mode = 11; eval_variant(&c, &v, "ctx stepmag4+ao+prevsign_nr (228)");
    v = base; v.ctx_mode = 4; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "combo2: stepmag4+tmul110+AR1");
    v = base; v.ctx_mode = 4; v.tmul = 110; v.ar1 = 16; v.prec = 13; eval_variant(&c, &v, "combo2 + prec13");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "combo3: stepmag4+psn+tmul110+AR1");
    v = base; v.ctx_mode = 5; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "combo4: stepmag4+ao+tmul110+AR1");
    v = base; v.ctx_mode = 10; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "combo5: stepmag4+mag8+tmul110+AR1");
    v = base; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "AR1+tmul110 (baseline ctx)");
    v = base; v.ctx_mode = 4; v.ar1 = 16; eval_variant(&c, &v, "stepmag4+AR1");
    v = base; v.ctx_mode = 4; v.tmul = 110; eval_variant(&c, &v, "stepmag4+tmul110");
    v = base; v.ctx_mode = 8; v.ar1 = 16; eval_variant(&c, &v, "stepmag4+psn+AR1");
    v = base; v.ctx_mode = 8; v.tmul = 110; eval_variant(&c, &v, "stepmag4+psn+tmul110");
    v = base; v.ctx_mode = 8; v.tmul = 105; v.ar1 = 16; eval_variant(&c, &v, "combo3b: stepmag4+psn+tmul105+AR1");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.one_state = 1; eval_variant(&c, &v, "combo3 + one_state");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.reset_w = 96; eval_variant(&c, &v, "combo3 + reset_w96");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.prec = 13; eval_variant(&c, &v, "combo3 + prec13");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.alpha = 1; eval_variant(&c, &v, "combo3 + alpha1");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.gain_scale = 95; eval_variant(&c, &v, "combo3 + gain95");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.rnum = 4; eval_variant(&c, &v, "combo3 + rnum4");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.prec = 13; v.table_v2 = 2; eval_variant(&c, &v, "DETAIL combo3+prec13");
    v = base; v.table_v2 = 2; eval_variant(&c, &v, "DETAIL baseline");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "DETAIL combo3 prec12");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.per_read_tmul = 1; eval_variant(&c, &v, "combo3 + per_read_tmul");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.prec = 13; v.per_read_tmul = 1; eval_variant(&c, &v, "combo3 + prec13 + per_read_tmul");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 8; eval_variant(&c, &v, "combo3 ar1=8");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 12; eval_variant(&c, &v, "combo3 ar1=12");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 20; eval_variant(&c, &v, "combo3 ar1=20");
    v = base; v.ctx_mode = 8; v.tmul = 108; v.ar1 = 16; eval_variant(&c, &v, "combo3 tmul=108");
    v = base; v.ctx_mode = 8; v.tmul = 112; v.ar1 = 16; eval_variant(&c, &v, "combo3 tmul=112");
    v = base; v.ctx_mode = 8; v.tmul = 115; v.ar1 = 16; eval_variant(&c, &v, "combo3 tmul=115");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.rnum = 2; eval_variant(&c, &v, "combo3 rnum=2");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.rnum = 4; eval_variant(&c, &v, "combo3 rnum=4");
    v = base; v.ctx_mode = 12; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode12 age2/3 split");
    v = base; v.ctx_mode = 13; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode13 act2@age>=4");
    v = base; v.ctx_mode = 14; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode14 mag6@age>=4");
    v = base; v.ctx_mode = 15; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode15 lv8@age>=4");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 8; v.rnum = 2; eval_variant(&c, &v, "combo3 rnum2 ar1=8 tmul110");
    v = base; v.ctx_mode = 8; v.tmul = 112; v.ar1 = 8; v.rnum = 2; eval_variant(&c, &v, "combo3 rnum2 ar1=8 tmul112");
    v = base; v.ctx_mode = 8; v.tmul = 114; v.ar1 = 8; v.rnum = 2; eval_variant(&c, &v, "combo3 rnum2 ar1=8 tmul114");
    v = base; v.ctx_mode = 8; v.tmul = 112; v.ar1 = 8; v.rnum = 2; v.prec = 13; eval_variant(&c, &v, "combo3 rnum2 ar1=8 tmul112 prec13");
    return 0;
}
