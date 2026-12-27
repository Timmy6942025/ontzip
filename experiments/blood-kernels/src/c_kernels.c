// C reference kernels for Blood vs C codegen comparison (experiments/blood-kernels).
// Range coder and rANS mirror src/bam/rans.blood; SCM predictor mirrors src/signal/scm3.blood;
// CM mixer mirrors experiments/fq-cm/src/{smix,qmix}.blood.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <zstd.h>

// ---------- binary adaptive range coder (BAMZ v1/v2, from src/ffi/bamz2_common.h) ----------
typedef struct { uint64_t low; uint32_t range; uint8_t cache; uint64_t cache_size; uint8_t *out; size_t len, cap; int over; } BEnc;
static inline void benc_init(BEnc *e, uint8_t *out, size_t cap) { e->low = 0; e->range = 0xFFFFFFFFu; e->cache = 0; e->cache_size = 1; e->out = out; e->len = 0; e->cap = cap; e->over = 0; }
static inline void benc_put(BEnc *e, uint8_t v) { if (e->len < e->cap) e->out[e->len++] = v; else e->over = 1; }
static inline void benc_shift(BEnc *e) {
    if ((e->low & 0xFFFFFFFFu) < 0xFF000000u || (e->low >> 32) != 0) {
        uint8_t carry = (uint8_t)(e->low >> 32);
        uint8_t temp = e->cache;
        do { benc_put(e, (uint8_t)(temp + carry)); temp = 0xFF; e->cache_size--; } while (e->cache_size != 0);
        e->cache = (uint8_t)((e->low >> 24) & 0xFF);
    }
    e->cache_size++;
    e->low = (e->low & 0x00FFFFFFu) << 8;
}
static inline void benc_bit(BEnc *e, uint32_t prob, uint8_t bit) {
    uint32_t bound = (e->range >> 12) * prob;
    if (bit == 0) e->range = bound; else { e->low += bound; e->range -= bound; }
    while (e->range < 0x01000000u) { e->range <<= 8; benc_shift(e); }
}
static inline void benc_finish(BEnc *e) { for (int i = 0; i < 5; i++) benc_shift(e); }

typedef struct { uint32_t code, range; const uint8_t *src; size_t len, pos; int over; } BDec;
static inline uint8_t bdec_next(BDec *d) { if (d->pos < d->len) return d->src[d->pos++]; d->over = 1; return 0; }
static inline void bdec_init(BDec *d, const uint8_t *src, size_t len) {
    d->code = 0; d->range = 0xFFFFFFFFu; d->src = src; d->len = len; d->pos = 0; d->over = 0;
    for (int i = 0; i < 5; i++) d->code = (d->code << 8) | bdec_next(d);
}
static inline uint8_t bdec_bit(BDec *d, uint32_t prob) {
    uint32_t bound = (d->range >> 12) * prob;
    uint8_t bit = 0;
    if (d->code < bound) d->range = bound; else { d->code -= bound; d->range -= bound; bit = 1; }
    while (d->range < 0x01000000u) { d->range <<= 8; d->code = (d->code << 8) | bdec_next(d); }
    return bit;
}
static inline uint32_t model_prob(const uint32_t *counts, uint64_t idx, const uint32_t *recip) {
    uint32_t c = counts[idx]; uint32_t n0 = c & 0xFFFF, n1 = c >> 16; uint32_t n = n0 + n1;
    uint32_t p1 = (uint32_t)((((uint64_t)(2 * n1 + 1) * recip[n]) >> 12));
    uint32_t p0 = 4096 - p1;
    if (p0 < 1) return 1; if (p0 > 4095) return 4095; return p0;
}
static inline void model_update(uint32_t *counts, uint64_t idx, uint8_t bit, uint32_t limit) {
    uint32_t c = counts[idx]; uint32_t n0 = c & 0xFFFF, n1 = c >> 16;
    uint32_t a = bit == 0 ? n0 + 1 : n0, b = bit == 1 ? n1 + 1 : n1;
    if (a + b >= limit) counts[idx] = ((a + 1) >> 1) | (((b + 1) >> 1) << 16);
    else counts[idx] = a | (b << 16);
}
static inline void benc_tree(BEnc *e, uint32_t *counts, uint64_t base, int nbits, uint32_t sym, const uint32_t *recip, uint32_t limit) {
    uint64_t m = 1;
    for (int i = nbits - 1; i >= 0; i--) {
        uint8_t bit = (uint8_t)((sym >> i) & 1);
        uint64_t idx = base + m;
        uint32_t p = model_prob(counts, idx, recip);
        benc_bit(e, p, bit);
        model_update(counts, idx, bit, limit);
        m = (m << 1) | bit;
    }
}
static inline uint32_t bdec_tree(BDec *d, uint32_t *counts, uint64_t base, int nbits, const uint32_t *recip, uint32_t limit) {
    uint64_t m = 1;
    for (int i = 0; i < nbits; i++) {
        uint64_t idx = base + m;
        uint32_t p = model_prob(counts, idx, recip);
        uint8_t bit = bdec_bit(d, p);
        model_update(counts, idx, bit, limit);
        m = (m << 1) | bit;
    }
    return (uint32_t)(m - (1u << nbits));
}

int64_t bk_range_enc(const uint8_t *syms, size_t n, uint8_t *out, size_t out_cap, uint32_t *counts, size_t counts_len, const uint32_t *recip, size_t recip_len) {
    (void)counts_len; (void)recip_len;
    BEnc e; benc_init(&e, out, out_cap);
    uint32_t prev = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t s = syms[i];
        uint32_t ctx = prev & 15;
        benc_tree(&e, counts, (uint64_t)ctx * 256, 8, s, recip, 4096);
        prev = s;
    }
    benc_finish(&e);
    return e.over ? -1 : (int64_t)e.len;
}
int64_t bk_range_dec(const uint8_t *comp, size_t comp_len, uint8_t *out, size_t n, uint32_t *counts, size_t counts_len, const uint32_t *recip, size_t recip_len) {
    (void)counts_len; (void)recip_len;
    BDec d; bdec_init(&d, comp, comp_len);
    uint32_t prev = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t ctx = prev & 15;
        uint32_t s = bdec_tree(&d, counts, (uint64_t)ctx * 256, 8, recip, 4096);
        out[i] = (uint8_t)s;
        prev = s;
    }
    return d.over ? -1 : (int64_t)d.pos;
}

// ---------- fq-cm range coder (p1 = P(bit=1); bit=1 -> range = bound) ----------
typedef struct { uint64_t low; uint32_t range; uint8_t cache; uint64_t cache_size; uint8_t *out; size_t len, cap; int over; } CEnc;
static inline void cenc_init(CEnc *e, uint8_t *out, size_t cap) { e->low = 0; e->range = 0xFFFFFFFFu; e->cache = 0; e->cache_size = 1; e->out = out; e->len = 0; e->cap = cap; e->over = 0; }
static inline void cenc_put(CEnc *e, uint8_t v) { if (e->len < e->cap) e->out[e->len++] = v; else e->over = 1; }
static inline void cenc_shift(CEnc *e) {
    if ((e->low & 0xFFFFFFFFu) < 0xFF000000u || (e->low >> 32) != 0) {
        uint8_t carry = (uint8_t)(e->low >> 32);
        uint8_t temp = e->cache;
        do { cenc_put(e, (uint8_t)(temp + carry)); temp = 0xFF; e->cache_size--; } while (e->cache_size != 0);
        e->cache = (uint8_t)((e->low >> 24) & 0xFF);
    }
    e->cache_size++;
    e->low = (e->low & 0x00FFFFFFu) << 8;
}
static inline void cenc_bit(CEnc *e, uint32_t p1, uint32_t bit) {
    uint32_t bound = (e->range >> 12) * p1;
    if (bit != 0) e->range = bound; else { e->low += bound; e->range -= bound; }
    while (e->range < 0x01000000u) { e->range <<= 8; cenc_shift(e); }
}
static inline void cenc_finish(CEnc *e) { for (int i = 0; i < 5; i++) cenc_shift(e); }
typedef struct { uint32_t code, range; const uint8_t *src; size_t len, pos; int over; } CDec;
static inline uint8_t cdec_next(CDec *d) { if (d->pos < d->len) return d->src[d->pos++]; d->over = 1; return 0; }
static inline void cdec_init(CDec *d, const uint8_t *src, size_t len) {
    d->code = 0; d->range = 0xFFFFFFFFu; d->src = src; d->len = len; d->pos = 0; d->over = 0;
    for (int i = 0; i < 5; i++) d->code = (d->code << 8) | cdec_next(d);
}
static inline uint32_t cdec_bit(CDec *d, uint32_t p1) {
    uint32_t bound = (d->range >> 12) * p1;
    uint32_t bit = 0;
    if (d->code < bound) { d->range = bound; bit = 1; } else { d->code -= bound; d->range -= bound; }
    while (d->range < 0x01000000u) { d->range <<= 8; d->code = (d->code << 8) | cdec_next(d); }
    return bit;
}

// ---------- multi-symbol rANS (BAMZ v1 QUAL style: 128 ctx x 128 sym, prec 10) ----------
#define BK_RANS_L (1u << 23)
int64_t bk_rans_enc_chunk(const uint8_t *syms, size_t syms_len, const uint8_t *ctxs, size_t ctxs_len, size_t start, size_t end, const uint16_t *freq, size_t freq_len, const uint16_t *cum, size_t cum_len, uint8_t *out, size_t out_cap) {
    (void)syms_len; (void)ctxs_len; (void)freq_len; (void)cum_len;
    if (out_cap < 8) return -1;
    uint32_t st = BK_RANS_L;
    size_t pos = out_cap;
    for (size_t i = end; i > start; ) {
        i--;
        uint32_t ctx = ctxs[i];
        uint32_t sym = syms[i];
        uint32_t f = freq[ctx * 128 + sym];
        uint32_t c = cum[ctx * 128 + sym];
        uint32_t x_max = ((BK_RANS_L >> 10) << 8) * f;
        while (st >= x_max) {
            if (pos == 0) return -1;
            out[--pos] = (uint8_t)(st & 0xFF);
            st >>= 8;
        }
        st = ((st / f) << 10) + (st % f) + c;
    }
    size_t rlen = out_cap - pos;
    if (rlen + 4 > out_cap) return -1;
    memmove(out + 4, out + pos, rlen);
    out[0] = (uint8_t)(st >> 24); out[1] = (uint8_t)(st >> 16); out[2] = (uint8_t)(st >> 8); out[3] = (uint8_t)st;
    return (int64_t)(4 + rlen);
}
int64_t bk_rans_dec_chunk(const uint8_t *comp, size_t comp_len, size_t start, size_t end, const uint32_t *tab, size_t tab_len, uint8_t *out, size_t out_len, uint32_t prev_init) {
    (void)tab_len; (void)out_len;
    if (comp_len < 4) return -1;
    uint32_t st = ((uint32_t)comp[0] << 24) | ((uint32_t)comp[1] << 16) | ((uint32_t)comp[2] << 8) | comp[3];
    size_t p = 4;
    uint32_t prev = prev_init;
    for (size_t i = start; i < end; i++) {
        uint32_t slot = st & 1023;
        uint32_t ev = tab[((prev << 10) | slot) & 0x1FFFF];
        uint32_t sy = ev & 0xFF;
        st = ((ev >> 20) + 1) * (st >> 10) + slot - ((ev >> 8) & 0xFFF);
        if (st < BK_RANS_L) {
            st = (st << 8) | comp[p];
            p++;
            if (st < BK_RANS_L) {
                st = (st << 8) | comp[p];
                p++;
            }
        }
        out[i - start] = (uint8_t)sy;
        prev = sy;
    }
    return (int64_t)p;
}

// ---------- SCM3 predictor pass (mirrors src/signal/scm3.blood) ----------
static const uint64_t S3_GAINS[64] = {
    25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL,
    283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL,
    523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL,
    738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL,
    932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL,
    1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL,
    1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL,
    1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL
};
static const uint8_t S3_LV_TAB[64] = {
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,
    3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4, 5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5
};
static const int32_t S3_CFG_TM[16] = {352,352,352,288,320,384,416,352,352,352,352,352,352,352,352,320};
static const int32_t S3_CFG_RM[16] = {256,256,256,256,256,256,256,224,288,256,256,256,256,256,256,256};
static const int32_t S3_CFG_BETA[16] = {2,2,2,2,2,2,2,2,2,0,4,2,2,2,2,2};
static const int32_t S3_CFG_RST[16] = {32,32,32,32,32,32,32,32,32,32,32,24,48,32,32,32};
static const int32_t S3_CFG_K0M[16] = {232,232,232,232,232,232,232,232,232,232,232,232,232,200,264,232};
static const int32_t S3_CFG_AR1[16] = {0,16,32,0,0,0,0,0,0,0,0,0,0,0,0,16};

static inline uint32_t rd_u32_c(const uint8_t *d, size_t at) { return (uint32_t)d[at] | ((uint32_t)d[at+1] << 8) | ((uint32_t)d[at+2] << 16) | ((uint32_t)d[at+3] << 24); }
static inline int16_t rd_i16_c(const uint8_t *d, size_t at) { return (int16_t)((uint16_t)d[at] | ((uint16_t)d[at+1] << 8)); }
static uint64_t isqrt64_c(uint64_t v) { if (!v) return 0; uint64_t x = v, y = (x + 1) / 2; while (y < x) { x = y; y = (x + v / x) / 2; } return x; }
static void read_sigma_c(const uint8_t *raw, size_t soff, uint64_t n, uint8_t *sq_o, int32_t *mean_o, uint16_t *stdq_o) {
    int64_t sum = 0, sum2 = 0;
    for (uint64_t i = 0; i < n; i++) { int64_t v = rd_i16_c(raw, soff + i * 2); sum += v; sum2 += v * v; }
    int64_t mean_i = sum / (int64_t)n;
    int64_t mean_c = mean_i < -32768 ? -32768 : (mean_i > 32767 ? 32767 : mean_i);
    int64_t var = sum2 / (int64_t)n - mean_i * mean_i; if (var < 1) var = 1;
    uint64_t sd = isqrt64_c((uint64_t)var);
    uint16_t stdq = sd < 1 ? 1 : (sd > 65535 ? 65535 : (uint16_t)sd);
    uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    uint32_t total_d2 = 0;
    if (n >= 3) {
        uint64_t span = n - 2, step = span > 8192 ? span / 8192 : 1;
        for (uint64_t j = 2; j < n; j += step) {
            int32_t d2 = (int32_t)rd_i16_c(raw, soff + j * 2) - 2 * (int32_t)rd_i16_c(raw, soff + (j - 1) * 2) + (int32_t)rd_i16_c(raw, soff + (j - 2) * 2);
            int32_t a = d2 < 0 ? -d2 : d2;
            hist[a > 1023 ? 1023 : a]++; total_d2++;
        }
    }
    uint32_t med = 0;
    if (total_d2) {
        uint32_t half = (total_d2 + 1) / 2, cum = 0;
        for (uint32_t b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } }
    }
    uint32_t sq0 = (med * 2421 + 500) / 1000;
    *sq_o = (uint8_t)(sq0 < 1 ? 1 : (sq0 > 255 ? 255 : sq0));
    *mean_o = (int32_t)mean_c;
    *stdq_o = stdq;
}
typedef struct { int32_t level, prev, prev_ri, T, ramp, inv_ramp, km, inv_std, sq, mean, k0m, ar1, rst; uint32_t age; } S3PredC;
static inline int32_t pred_round_c(const S3PredC *p) { int32_t q = p->level >> 8, f = p->level & 255; return q + (f > 128 ? 1 : 0); }
static inline int32_t k0b_of_c(uint32_t age, int32_t km, int32_t k0m) {
    uint64_t ag = age < 63 ? age : 63; uint64_t g = S3_GAINS[ag];
    int32_t k0a = (int32_t)(g & 4294967295ULL);
    int32_t k0 = (int32_t)(((int64_t)k0a * km) >> 8);
    return (int32_t)(((int64_t)k0 * k0m) >> 8);
}
static inline void pred_update_c(S3PredC *p, int32_t x, int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    int32_t t_lo = p->T - p->ramp, t_hi = p->T + p->ramp;
    int32_t w0 = (int32_t)(((int64_t)(a - t_lo) * p->inv_ramp) >> 8);
    int32_t w1 = a <= t_lo ? 0 : w0;
    int32_t w = a >= t_hi ? 256 : w1;
    int32_t k0b = k0b_of_c(p->age, p->km, p->k0m);
    int32_t lvl_u = p->level + (int32_t)(((int64_t)ri * k0b) >> 8);
    int32_t level = lvl_u + (int32_t)(((int64_t)w * (((int64_t)x << 8) - lvl_u)) >> 8);
    int reset = w > p->rst;
    p->level = level; p->prev = ri; p->prev_ri = ri; p->age = reset ? 0 : p->age + 1;
}
static inline uint32_t ctx_mode0_c(uint32_t ag, int64_t dc0, uint32_t ap, uint32_t pv, uint32_t s2c) {
    uint32_t lvb = S3_LV_TAB[(dc0 + 32) & 63];
    uint32_t a9 = ag < 1 ? 0 : ag < 2 ? 1 : ag < 3 ? 2 : ag < 4 ? 3 : ag < 8 ? 4 : ag < 16 ? 5 : ag < 32 ? 6 : ag < 64 ? 7 : 8;
    uint32_t pab5 = ap < 6 ? 0 : ap < 12 ? 1 : ap < 24 ? 2 : ap < 48 ? 3 : 4;
    return ((((a9 * 6 + lvb) * 5 + pab5) * 2 + pv) * 2 + s2c);
}
static inline uint32_t sym_of_c(int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri; uint32_t neg = ri < 0 ? 1 : 0;
    if (a <= 3) { if (a == 0) return 0; return 1 + (uint32_t)(a - 1) * 2 + neg; }
    if (a < 28) return 7 + (uint32_t)(a - 4) / 2 * 2 + neg;
    if (a < 60) return 31 + (uint32_t)(a - 28) / 4 * 2 + neg;
    if (a < 124) return 47 + (uint32_t)(a - 60) / 8 * 2 + neg;
    if (a < 252) return 63 + (uint32_t)(a - 124) / 16 * 2 + neg;
    if (a < 508) return 79 + (uint32_t)(a - 252) / 32 * 2 + neg;
    if (a < 1020) return 95 + (uint32_t)(a - 508) / 64 * 2 + neg;
    if (a < 2044) return 111 + (uint32_t)(a - 1020) / 128 * 2 + neg;
    if (a < 4092) return 127 + (uint32_t)(a - 2044) / 256 * 2 + neg;
    return 143;
}
int64_t bk_scm_pred(const uint8_t *raw, size_t raw_len, uint32_t *counts, size_t counts_len, uint64_t *out_hash, size_t out_hash_len) {
    (void)counts_len; (void)out_hash_len;
    size_t pos = 16;
    uint64_t total = 0;
    uint64_t hash = 0;
    while (pos + 54 <= raw_len) {
        uint64_t n = rd_u32_c(raw, pos + 50);
        if (pos + 54 + n * 2 > raw_len) break;
        size_t soff = pos + 54;
        if (n == 0) { pos += 54; continue; }
        uint8_t sq; int32_t mean; uint16_t stdq;
        read_sigma_c(raw, soff, n, &sq, &mean, &stdq);
        int32_t first = rd_i16_c(raw, soff);
        int32_t tm = S3_CFG_TM[0], rm = S3_CFG_RM[0], beta = S3_CFG_BETA[0];
        int32_t t0 = (sq * 99 + 80) / 160; int32_t T = (t0 * tm + 128) >> 8;
        int32_t r0 = (sq * 3 + 5) / 10; int32_t r1 = (r0 * rm + 128) >> 8;
        int32_t ramp = r1 < 1 ? 1 : r1; int32_t inv_ramp = 32768 / ramp;
        int32_t km0 = 256 + beta * (sq - 48); int32_t km = km0 < 128 ? 128 : (km0 > 512 ? 512 : km0);
        S3PredC p = { first << 8, 0, 0, T, ramp, inv_ramp, km, 1048576 / stdq, sq, mean, S3_CFG_K0M[0], S3_CFG_AR1[0], S3_CFG_RST[0], 0 };
        uint32_t s2c = sq < 54 ? 0 : 1;
        for (uint64_t i = 1; i < n; i++) {
            int32_t x = rd_i16_c(raw, soff + i * 2);
            int32_t ri = x - pred_round_c(&p);
            int32_t ri_sym = p.ar1 != 0 ? ri - ((p.prev_ri * p.ar1) >> 8) : ri;
            int64_t d = (int64_t)((p.level >> 8) - p.mean);
            int64_t dn = (d * 16 * (int64_t)p.inv_std) >> 20;
            int64_t dc0 = dn < -32 ? -32 : (dn > 31 ? 31 : dn);
            uint32_t ag = p.age < 64 ? p.age : 64;
            int32_t a = p.prev < 0 ? -p.prev : p.prev;
            uint32_t ap = a < 63 ? (uint32_t)a : 63;
            uint32_t pv = p.prev < 0 ? 1 : 0;
            uint32_t ctx = ctx_mode0_c(ag, dc0, ap, pv, s2c);
            uint32_t sym = sym_of_c(ri_sym);
            counts[(uint64_t)ctx * 144 + sym]++;
            hash += (uint64_t)ctx * 131 + sym;
            pred_update_c(&p, x, ri);
        }
        total += n;
        pos += 54 + n * 2;
    }
    *out_hash = hash;
    return (int64_t)total;
}

// ---------- FQZ4 CM mixer kernels (mirrors experiments/fq-cm/src/{smix,qmix}.blood) ----------
#define SM_N 9
#define SM_OFF4 0ULL
#define SM_OFF6 (256ULL * 4)
#define SM_OFF8 (SM_OFF6 + 4096ULL * 4)
#define SM_OFF9 (SM_OFF8 + 65536ULL * 4)
#define SM_OFF10 (SM_OFF9 + 262144ULL * 4)
#define SM_OFF12 (SM_OFF10 + 1048576ULL * 4)
#define SM_OFF14 (SM_OFF12 + 1048576ULL * 4)
#define SM_OFF16 (SM_OFF14 + 1048576ULL * 4)
#define SM_OFFM (SM_OFF16 + 1048576ULL * 4)
#define SM_TOTAL (SM_OFFM + 21ULL * 4)
static const uint64_t SM_OFFS[9] = { SM_OFF4, SM_OFF6, SM_OFF8, SM_OFF9, SM_OFF10, SM_OFF12, SM_OFF14, SM_OFF16, SM_OFFM };
#define SEQ_LIMIT 16384u
#define QLIMIT 1024u
#define QEXTRA 4
#define QNMODELS 8
#define QOFF0 0ULL
#define QOFF1 128ULL
#define QOFF2 (QOFF1 + 89ULL * 128)
#define QOFF3 (QOFF2 + 89ULL * 89 * 128)
#define QOFF4 (QOFF3 + 89ULL * 89 * 4 * 5 * 128)
#define QOFF5 (QOFF4 + 89ULL * 89 * 5 * 128)
#define QSIZE5 (89ULL * 89 * 5 * 5 * 128)
#define QHASH_BITS 18u
#define QHSIZE (1ULL << QHASH_BITS)
#define QOFF6 (QOFF5 + QSIZE5)
#define QOFF7 (QOFF6 + QHSIZE * 128)
#define QTOTAL (QOFF7 + QHSIZE * 128)
static const uint64_t QOFFS[8] = { QOFF0, QOFF1, QOFF2, QOFF3, QOFF4, QOFF5, QOFF6, QOFF7 };

static uint32_t *make_recip_c(void) {
    uint32_t *r = (uint32_t *)malloc(SEQ_LIMIT * sizeof(uint32_t));
    for (uint32_t n = 0; n < SEQ_LIMIT; n++) r[n] = (uint32_t)(65536ULL / (n + 1));
    return r;
}
static int32_t *make_stretch_c(void) {
    int32_t *t = (int32_t *)malloc(4096 * sizeof(int32_t));
    for (uint32_t p = 0; p < 4096; p++) {
        double pf = p == 0 ? 0.5 : (p == 4095 ? 4095.5 : (double)p);
        int32_t v = (int32_t)(log(pf / (4096.0 - pf)) * 256.0);
        if (v < -2047) v = -2047; if (v > 2047) v = 2047;
        t[p] = v;
    }
    return t;
}
static uint32_t *make_squash_c(void) {
    uint32_t *t = (uint32_t *)malloc(4096 * sizeof(uint32_t));
    for (uint32_t x = 0; x < 4096; x++) {
        double xf = ((double)x - 2048.0) / 256.0;
        uint32_t p = (uint32_t)(4096.0 / (1.0 + exp(-xf)));
        if (p < 1) p = 1; if (p > 4095) p = 4095;
        t[x] = p;
    }
    return t;
}
static uint16_t *make_apm_c(uint64_t n) {
    uint16_t *t = (uint16_t *)malloc(n * sizeof(uint16_t));
    for (uint64_t i = 0; i < n; i++) {
        uint64_t bin = i % 33;
        uint64_t v = bin * 128;
        if (v < 1) v = 1; if (v > 4095) v = 4095;
        t[i] = (uint16_t)v;
    }
    return t;
}
static inline int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline uint32_t qpred_c(const uint32_t *counts, const uint32_t *recip, uint64_t idx) {
    uint32_t v = counts[idx]; uint32_t n0 = v & 0xFFFF, n1 = v >> 16; uint32_t n = n0 + n1;
    uint32_t p = (uint32_t)((((uint64_t)(2 * n1 + 1) * recip[n]) >> 5));
    return p < 1 ? 1 : (p > 4095 ? 4095 : p);
}
static inline void qupd_c(uint32_t *counts, uint64_t idx, uint32_t bit) {
    uint32_t v = counts[idx]; uint32_t n0 = v & 0xFFFF, n1 = v >> 16;
    uint32_t nn0 = n0, nn1 = n1;
    if (bit) nn1++; else nn0++;
    if (nn0 + nn1 >= QLIMIT) { nn0 = (nn0 + 1) >> 1; nn1 = (nn1 + 1) >> 1; }
    counts[idx] = nn0 | (nn1 << 16);
}
static inline void sm_upd_c(uint32_t *counts, uint64_t idx, uint32_t bit) {
    uint32_t v = counts[idx]; uint32_t n0 = v & 0xFFFF, n1 = v >> 16;
    uint32_t nn0 = n0, nn1 = n1;
    if (bit) nn1++; else nn0++;
    if (nn0 + nn1 >= SEQ_LIMIT) { nn0 = (nn0 + 1) >> 1; nn1 = (nn1 + 1) >> 1; }
    counts[idx] = nn0 | (nn1 << 16);
}

typedef struct {
    uint32_t *counts; int32_t *w; uint32_t *recip; int32_t *stretch; uint32_t *squash; uint16_t *apm;
    uint8_t *hist; uint32_t *table; uint64_t mpos, mlen, hctx, rlen; size_t hist_len;
} CSMix;
static CSMix *smix_new_c(void) {
    CSMix *m = (CSMix *)calloc(1, sizeof(CSMix));
    m->counts = (uint32_t *)calloc(SM_TOTAL, sizeof(uint32_t));
    m->w = (int32_t *)malloc(4 * 4 * SM_N * sizeof(int32_t));
    for (int i = 0; i < 4 * 4 * SM_N; i++) m->w[i] = 65536 / SM_N;
    m->recip = make_recip_c(); m->stretch = make_stretch_c(); m->squash = make_squash_c();
    m->apm = make_apm_c(4 * 4 * 33);
    m->hist = (uint8_t *)malloc(268435456ULL);
    m->table = (uint32_t *)calloc(1ULL << 22, sizeof(uint32_t));
    return m;
}
static void smix_free_c(CSMix *m) { free(m->counts); free(m->w); free(m->recip); free(m->stretch); free(m->squash); free(m->apm); free(m->hist); free(m->table); free(m); }
static void sm_reset_read_c(CSMix *m) { m->mpos = 0; m->mlen = 0; m->hctx = 0; m->rlen = 0; }
static uint64_t sm_match_ctx_c(const CSMix *m) {
    if (m->mlen >= 16 && m->mpos < m->hist_len) {
        uint64_t psym = m->hist[m->mpos];
        uint64_t b = m->mlen <= 16 ? 0 : m->mlen <= 20 ? 1 : m->mlen <= 32 ? 2 : m->mlen <= 64 ? 3 : 4;
        return 1 + b * 4 + psym;
    }
    return 0;
}
static void sm_ctxs_c(const CSMix *m, uint64_t hist, uint64_t *ctxs) {
    ctxs[0] = hist & 0xFF;
    ctxs[1] = hist & 0xFFF;
    ctxs[2] = hist & 0xFFFF;
    ctxs[3] = hist & 0x3FFFF;
    ctxs[4] = hist & 0xFFFFF;
    ctxs[5] = ((hist & 0xFFFFF) ^ (((hist >> 20) & 0xF) * 0x9E37)) & 0xFFFFF;
    ctxs[6] = ((hist & 0xFFFFF) ^ (((hist >> 20) & 0xFF) * 0x9E37)) & 0xFFFFF;
    ctxs[7] = ((hist & 0xFFFFF) ^ (((hist >> 20) & 0xFFF) * 0x9E37)) & 0xFFFFF;
    ctxs[8] = sm_match_ctx_c(m);
}
static void sm_update_c(CSMix *m, uint32_t sym) {
    if (m->mlen >= 16) {
        uint8_t pred = m->hist[m->mpos];
        if (pred == (uint8_t)sym) { m->mpos++; m->mlen++; } else { m->mlen = 0; m->mpos = 0; }
    }
    m->hist[m->hist_len++] = (uint8_t)sym;
    m->hctx = ((m->hctx << 2) | sym) & 0xFFFFFFFFULL;
    m->rlen++;
    uint64_t h = ((m->hctx * 2654435761ULL) >> 32) & 0x3FFFFF;
    uint64_t p = m->table[h];
    size_t hl = m->hist_len;
    if (m->mlen < 16 && m->rlen >= 16 && p >= 16 && p < hl) {
        int ok = 1;
        for (int k = 0; k < 16; k++) if (m->hist[p - 16 + k] != m->hist[hl - 16 + k]) { ok = 0; break; }
        if (ok) { m->mpos = p; m->mlen = 16; }
    }
    m->table[h] = (uint32_t)hl;
}
static void smix_bit_enc_c(CEnc *e, CSMix *m, const uint64_t *ctxs, uint64_t prevb, uint64_t node, uint32_t bit) {
    uint64_t idxs[SM_N]; int64_t sts[SM_N];
    uint64_t wb = (node * 4 + prevb) * SM_N;
    int64_t dot = 0;
    for (int k = 0; k < SM_N; k++) {
        uint64_t idx = SM_OFFS[k] + ctxs[k] * 4 + node;
        idxs[k] = idx;
        int64_t st = m->stretch[qpred_c(m->counts, m->recip, idx)];
        sts[k] = st;
        dot += (int64_t)m->w[wb + k] * st;
    }
    int32_t logit = clamp_i32((int32_t)(dot >> 16), -2047, 2047);
    uint32_t pmix = m->squash[logit + 2048];
    uint64_t abase = (node * 4 + prevb) * 33;
    uint64_t bin = pmix >> 7;
    uint32_t frac = pmix & 127;
    uint32_t t0 = m->apm[abase + bin], t1 = m->apm[abase + bin + 1];
    uint32_t papm = (t0 * (128 - frac) + t1 * frac) >> 7;
    uint32_t pfin = (uint32_t)clamp_i32((int32_t)((pmix + 3 * papm) >> 2), 1, 4095);
    cenc_bit(e, pfin, bit);
    int32_t target = (int32_t)(bit << 12);
    m->apm[abase + bin] = (uint16_t)clamp_i32((int32_t)t0 + ((target - (int32_t)t0) >> 5), 1, 4095);
    m->apm[abase + bin + 1] = (uint16_t)clamp_i32((int32_t)t1 + ((target - (int32_t)t1) >> 5), 1, 4095);
    int64_t err = (int64_t)(bit << 12) - (int64_t)pmix;
    for (int k = 0; k < SM_N; k++) {
        m->w[wb + k] = clamp_i32(m->w[wb + k] + (int32_t)((err * sts[k]) >> 14), -262144, 262144);
        sm_upd_c(m->counts, idxs[k], bit);
    }
}
static uint32_t smix_bit_dec_c(CDec *d, CSMix *m, const uint64_t *ctxs, uint64_t prevb, uint64_t node) {
    uint64_t idxs[SM_N]; int64_t sts[SM_N];
    uint64_t wb = (node * 4 + prevb) * SM_N;
    int64_t dot = 0;
    for (int k = 0; k < SM_N; k++) {
        uint64_t idx = SM_OFFS[k] + ctxs[k] * 4 + node;
        idxs[k] = idx;
        int64_t st = m->stretch[qpred_c(m->counts, m->recip, idx)];
        sts[k] = st;
        dot += (int64_t)m->w[wb + k] * st;
    }
    int32_t logit = clamp_i32((int32_t)(dot >> 16), -2047, 2047);
    uint32_t pmix = m->squash[logit + 2048];
    uint64_t abase = (node * 4 + prevb) * 33;
    uint64_t bin = pmix >> 7;
    uint32_t frac = pmix & 127;
    uint32_t t0 = m->apm[abase + bin], t1 = m->apm[abase + bin + 1];
    uint32_t papm = (t0 * (128 - frac) + t1 * frac) >> 7;
    uint32_t pfin = (uint32_t)clamp_i32((int32_t)((pmix + 3 * papm) >> 2), 1, 4095);
    uint32_t bit = cdec_bit(d, pfin);
    int32_t target = (int32_t)(bit << 12);
    m->apm[abase + bin] = (uint16_t)clamp_i32((int32_t)t0 + ((target - (int32_t)t0) >> 5), 1, 4095);
    m->apm[abase + bin + 1] = (uint16_t)clamp_i32((int32_t)t1 + ((target - (int32_t)t1) >> 5), 1, 4095);
    int64_t err = (int64_t)(bit << 12) - (int64_t)pmix;
    for (int k = 0; k < SM_N; k++) {
        m->w[wb + k] = clamp_i32(m->w[wb + k] + (int32_t)((err * sts[k]) >> 14), -262144, 262144);
        sm_upd_c(m->counts, idxs[k], bit);
    }
    return bit;
}
static void smix_enc_base_c(BEnc *e, CSMix *m, uint64_t hist, uint64_t prevb, uint32_t sym) {
    uint64_t ctxs[SM_N]; sm_ctxs_c(m, hist, ctxs);
    uint32_t b0 = sym >> 1;
    smix_bit_enc_c(e, m, ctxs, prevb, 1, b0);
    smix_bit_enc_c(e, m, ctxs, prevb, 2 + b0, sym & 1);
    sm_update_c(m, sym);
}
static uint32_t smix_dec_base_c(BDec *d, CSMix *m, uint64_t hist, uint64_t prevb) {
    uint64_t ctxs[SM_N]; sm_ctxs_c(m, hist, ctxs);
    uint32_t b0 = smix_bit_dec_c(d, m, ctxs, prevb, 1);
    uint32_t b1 = smix_bit_dec_c(d, m, ctxs, prevb, 2 + b0);
    uint32_t sym = (b0 << 1) | b1;
    sm_update_c(m, sym);
    return sym;
}
int64_t bk_cm_smix_enc(const uint8_t *syms, size_t n, uint8_t *out, size_t out_cap, uint64_t *out_hash, size_t out_hash_len) {
    (void)out_hash_len;
    CSMix *m = smix_new_c();
    CEnc e; cenc_init(&e, out, out_cap);
    uint64_t hist = 0, prevb = 0;
    sm_reset_read_c(m);
    for (size_t i = 0; i < n; i++) {
        uint32_t sym = syms[i];
        smix_enc_base_c(&e, m, hist, prevb, sym);
        hist = ((hist << 2) | sym) & 0xFFFFFFFFFFULL;
        prevb = sym;
        if ((i & 1023) == 1023) { hist = 0; prevb = 0; sm_reset_read_c(m); }
    }
    cenc_finish(&e);
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < e.len; i++) { h ^= e.out[i]; h *= 1099511628211ULL; }
    *out_hash = h;
    smix_free_c(m);
    return e.over ? -1 : (int64_t)e.len;
}
int64_t bk_cm_smix_dec(const uint8_t *comp, size_t comp_len, size_t n, uint8_t *out, size_t out_len, uint64_t *out_hash, size_t out_hash_len) {
    (void)out_len; (void)out_hash_len;
    CSMix *m = smix_new_c();
    CDec d; cdec_init(&d, comp, comp_len);
    uint64_t hist = 0, prevb = 0;
    sm_reset_read_c(m);
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) {
        uint32_t sym = smix_dec_base_c(&d, m, hist, prevb);
        out[i] = (uint8_t)sym;
        h ^= (uint64_t)sym; h *= 1099511628211ULL;
        hist = ((hist << 2) | sym) & 0xFFFFFFFFFFULL;
        prevb = sym;
        if ((i & 1023) == 1023) { hist = 0; prevb = 0; sm_reset_read_c(m); }
    }
    *out_hash = h;
    smix_free_c(m);
    return d.over ? -1 : (int64_t)d.pos;
}

typedef struct {
    uint32_t *counts; int32_t *w; uint32_t *recip; int32_t *stretch; uint32_t *squash; uint16_t *apm;
} CQMix;
static CQMix *qmix_new_c(void) {
    CQMix *m = (CQMix *)calloc(1, sizeof(CQMix));
    m->counts = (uint32_t *)calloc(QTOTAL, sizeof(uint32_t));
    m->w = (int32_t *)malloc(128 * QNMODELS * sizeof(int32_t));
    for (int i = 0; i < 128 * QNMODELS; i++) m->w[i] = 65536 / QNMODELS;
    m->recip = make_recip_c(); m->stretch = make_stretch_c(); m->squash = make_squash_c();
    m->apm = make_apm_c(128 * 8 * 33);
    return m;
}
static void qmix_free_c(CQMix *m) { free(m->counts); free(m->w); free(m->recip); free(m->stretch); free(m->squash); free(m->apm); free(m); }
static void qmix_enc_c(CEnc *e, CQMix *m, const uint64_t *ctxs, uint32_t sym) {
    uint64_t node = 1;
    for (int i = 0; i < 7; i++) {
        uint32_t shift = (uint32_t)(6 - i);
        uint32_t bit = (sym >> shift) & 1;
        uint64_t idxs[QNMODELS]; int64_t sts[QNMODELS];
        uint64_t wb = node * QNMODELS;
        int64_t dot = 0;
        for (int k = 0; k < QNMODELS; k++) {
            uint64_t idx = QOFFS[k] + ctxs[k] * 128 + node;
            idxs[k] = idx;
            int64_t st = m->stretch[qpred_c(m->counts, m->recip, idx)];
            sts[k] = st;
            dot += (int64_t)m->w[wb + k] * st;
        }
        int32_t logit = clamp_i32((int32_t)(dot >> 16), -2047, 2047);
        uint32_t pmix = m->squash[logit + 2048];
        uint64_t ac = ctxs[1] >> 4;
        uint64_t abase = (node * 8 + ac) * 33;
        uint64_t bin = pmix >> 7;
        uint32_t frac = pmix & 127;
        uint32_t t0 = m->apm[abase + bin], t1 = m->apm[abase + bin + 1];
        uint32_t papm = (t0 * (128 - frac) + t1 * frac) >> 7;
        uint32_t pfin = (uint32_t)clamp_i32((int32_t)((pmix * 2 + papm * 2) >> 2), 1, 4095);
        cenc_bit(e, pfin, bit);
        int32_t target = (int32_t)(bit << 12);
        m->apm[abase + bin] = (uint16_t)clamp_i32((int32_t)t0 + ((target - (int32_t)t0) >> 6), 1, 4095);
        m->apm[abase + bin + 1] = (uint16_t)clamp_i32((int32_t)t1 + ((target - (int32_t)t1) >> 6), 1, 4095);
        int64_t err = (int64_t)(bit << 12) - (int64_t)pmix;
        for (int k = 0; k < QNMODELS; k++) {
            m->w[wb + k] = clamp_i32(m->w[wb + k] + (int32_t)((err * sts[k]) >> 14), -262144, 262144);
            qupd_c(m->counts, idxs[k], bit);
        }
        node = node * 2 + bit;
    }
}
static uint32_t qmix_dec_c(CDec *d, CQMix *m, const uint64_t *ctxs) {
    uint64_t node = 1; uint32_t sym = 0;
    for (int i = 0; i < 7; i++) {
        uint64_t idxs[QNMODELS]; int64_t sts[QNMODELS];
        uint64_t wb = node * QNMODELS;
        int64_t dot = 0;
        for (int k = 0; k < QNMODELS; k++) {
            uint64_t idx = QOFFS[k] + ctxs[k] * 128 + node;
            idxs[k] = idx;
            int64_t st = m->stretch[qpred_c(m->counts, m->recip, idx)];
            sts[k] = st;
            dot += (int64_t)m->w[wb + k] * st;
        }
        int32_t logit = clamp_i32((int32_t)(dot >> 16), -2047, 2047);
        uint32_t pmix = m->squash[logit + 2048];
        uint64_t ac = ctxs[1] >> 4;
        uint64_t abase = (node * 8 + ac) * 33;
        uint64_t bin = pmix >> 7;
        uint32_t frac = pmix & 127;
        uint32_t t0 = m->apm[abase + bin], t1 = m->apm[abase + bin + 1];
        uint32_t papm = (t0 * (128 - frac) + t1 * frac) >> 7;
        uint32_t pfin = (uint32_t)clamp_i32((int32_t)((pmix * 2 + papm * 2) >> 2), 1, 4095);
        uint32_t bit = cdec_bit(d, pfin);
        sym = (sym << 1) | bit;
        int32_t target = (int32_t)(bit << 12);
        m->apm[abase + bin] = (uint16_t)clamp_i32((int32_t)t0 + ((target - (int32_t)t0) >> 6), 1, 4095);
        m->apm[abase + bin + 1] = (uint16_t)clamp_i32((int32_t)t1 + ((target - (int32_t)t1) >> 6), 1, 4095);
        int64_t err = (int64_t)(bit << 12) - (int64_t)pmix;
        for (int k = 0; k < QNMODELS; k++) {
            m->w[wb + k] = clamp_i32(m->w[wb + k] + (int32_t)((err * sts[k]) >> 14), -262144, 262144);
            qupd_c(m->counts, idxs[k], bit);
        }
        node = node * 2 + bit;
    }
    return sym;
}
int64_t bk_cm_qmix_enc(const uint8_t *syms, size_t n, const uint64_t *ctxs, size_t ctxs_len, uint8_t *out, size_t out_cap, uint64_t *out_hash, size_t out_hash_len) {
    (void)ctxs_len; (void)out_hash_len;
    CQMix *m = qmix_new_c();
    CEnc e; cenc_init(&e, out, out_cap);
    for (size_t i = 0; i < n; i++) qmix_enc_c(&e, m, ctxs + i * 8, syms[i]);
    cenc_finish(&e);
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < e.len; i++) { h ^= e.out[i]; h *= 1099511628211ULL; }
    *out_hash = h;
    qmix_free_c(m);
    return e.over ? -1 : (int64_t)e.len;
}
int64_t bk_cm_qmix_dec(const uint8_t *comp, size_t comp_len, const uint64_t *ctxs, size_t ctxs_len, size_t n, uint8_t *out, size_t out_len, uint64_t *out_hash, size_t out_hash_len) {
    (void)ctxs_len; (void)out_len; (void)out_hash_len;
    CQMix *m = qmix_new_c();
    CDec d; cdec_init(&d, comp, comp_len);
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) {
        uint32_t sym = qmix_dec_c(&d, m, ctxs + i * 8);
        out[i] = (uint8_t)sym;
        h ^= (uint64_t)sym; h *= 1099511628211ULL;
    }
    *out_hash = h;
    qmix_free_c(m);
    return d.over ? -1 : (int64_t)d.pos;
}

// ---------- zstd via libzstd (C FFI reference) ----------
int64_t bk_zstd_compress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap, int level) {
    size_t r = ZSTD_compress(dst, cap, src, n, level);
    if (ZSTD_isError(r)) return -1;
    return (int64_t)r;
}
int64_t bk_zstd_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    size_t r = ZSTD_decompress(dst, cap, src, n);
    if (ZSTD_isError(r)) return -1;
    return (int64_t)r;
}
