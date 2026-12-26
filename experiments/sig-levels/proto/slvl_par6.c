// Signal E: full prototype codec (predictor + 540-ctx rANS + u8 RLE tables) for validation.
// Build: clang -O3 -fwrapv -o slvl slvl.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#if CTX_MODE == 0 || CTX_MODE == 6 || CTX_MODE == 7
#define NCTX 540
#elif CTX_MODE == 2
#define NCTX 648
#else
#define NCTX 1080
#endif
#define NSYM 168
#define PROB_BITS 12
#define TOT 4096
#define RANS_L 8388608u
#define NC 8
#ifndef LUT_SHIFT
#define LUT_SHIFT 4
#endif
#define LUT_NB (4096 >> LUT_SHIFT)
#ifndef BETA
#define BETA 4
#endif
#ifndef GAMMA
#define GAMMA 0
#endif
#ifndef K1M
#define K1M 0
#endif
#ifndef CTX_MODE
#define CTX_MODE 0
#endif
#ifndef TM
#define TM 288
#endif
#ifndef RM
#define RM 240
#endif
#ifndef K0M
#define K0M 208
#endif

static const uint64_t GAINS[64] = {25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL, 283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL, 523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL, 738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL, 932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL, 1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL, 1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL, 1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL};
static const uint8_t AGE_TAB[65] = {0,1,2,3,4,4,4,4,5,5,5,5,5,5,5,5,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,8};
static const uint8_t PAB_TAB[64] = {0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4};
static const uint8_t CTX_TAB[128] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5};

static inline int32_t ctx540(uint32_t age, int32_t level, int32_t read_mean, int32_t prev, int32_t prev2, int32_t lastjump, int32_t act) {
    int32_t d = (level >> 8) - read_mean;
    int32_t dc = d < -64 ? -64 : d > 63 ? 63 : d;
    uint32_t ag = age < 64 ? age : 64;
    int32_t a = prev < 0 ? -prev : prev;
    uint32_t pa = a < 63 ? (uint32_t)a : 63;
    return (int32_t)(((AGE_TAB[ag] * 6 + CTX_TAB[(dc + 64) & 127]) * 5 + PAB_TAB[pa]) * 2 + (prev < 0 ? 1 : 0));
}
static inline int sym168(int32_t ri, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= 3) { *eb = 0; *ev = 0; return a == 0 ? 0 : 1 + (a - 1) * 2 + neg; }
    else if (a < 52) { int d = a - 4; *eb = 1; *ev = d & 1; return 7 + (d >> 1) * 2 + neg; }
    else if (a < 84) { int d = a - 52; *eb = 2; *ev = d & 3; return 55 + (d >> 2) * 2 + neg; }
    else if (a < 148) { int d = a - 84; *eb = 3; *ev = d & 7; return 71 + (d >> 3) * 2 + neg; }
    else if (a < 276) { int d = a - 148; *eb = 4; *ev = d & 15; return 87 + (d >> 4) * 2 + neg; }
    else if (a < 532) { int d = a - 276; *eb = 5; *ev = d & 31; return 103 + (d >> 5) * 2 + neg; }
    else if (a < 1044) { int d = a - 532; *eb = 6; *ev = d & 63; return 119 + (d >> 6) * 2 + neg; }
    else if (a < 2068) { int d = a - 1044; *eb = 7; *ev = d & 127; return 135 + (d >> 7) * 2 + neg; }
    else if (a < 4116) { int d = a - 2068; *eb = 8; *ev = d & 255; return 151 + (d >> 8) * 2 + neg; }
    else { *eb = 32; *ev = (uint32_t)ri; return 167; }
}
// decode symbol + extra bits -> ri
static inline int32_t unsym168(int sym, uint32_t ev, int eb) {
    if (sym == 167) return (int32_t)ev;
    if (sym == 0) return 0;
    if (sym <= 6) { int a = (sym - 1) / 2 + 1; int neg = (sym - 1) & 1; return neg ? -a : a; }
    int base, lo, eb2, neg;
    if (sym < 55) { base = 7; lo = 4; eb2 = 1; }
    else if (sym < 71) { base = 55; lo = 52; eb2 = 2; }
    else if (sym < 87) { base = 71; lo = 84; eb2 = 3; }
    else if (sym < 103) { base = 87; lo = 148; eb2 = 4; }
    else if (sym < 119) { base = 103; lo = 276; eb2 = 5; }
    else if (sym < 135) { base = 119; lo = 532; eb2 = 6; }
    else if (sym < 151) { base = 135; lo = 1044; eb2 = 7; }
    else { base = 151; lo = 2068; eb2 = 8; }
    int d = sym - base; neg = d & 1; int bucket = d >> 1;
    int a = lo + (bucket << eb2) + (int)ev;
    return neg ? -a : a;
}

static uint8_t EB_TAB[NSYM], BASE_TAB[NSYM]; static uint16_t LO_TAB[NSYM];
static void init_sym_tabs(void) {
    for (int sym = 0; sym < NSYM; sym++) {
        int eb, base, lo;
        if (sym == 167) { eb = 32; base = 167; lo = 0; }
        else if (sym == 0) { eb = 0; base = 0; lo = 0; }
        else if (sym <= 6) { eb = 0; base = 1; lo = 1; }
        else if (sym < 55) { eb = 1; base = 7; lo = 4; }
        else if (sym < 71) { eb = 2; base = 55; lo = 52; }
        else if (sym < 87) { eb = 3; base = 71; lo = 84; }
        else if (sym < 103) { eb = 4; base = 87; lo = 148; }
        else if (sym < 119) { eb = 5; base = 103; lo = 276; }
        else if (sym < 135) { eb = 6; base = 119; lo = 532; }
        else if (sym < 151) { eb = 7; base = 135; lo = 1044; }
        else { eb = 8; base = 151; lo = 2068; }
        EB_TAB[sym] = (uint8_t)eb; BASE_TAB[sym] = (uint8_t)base; LO_TAB[sym] = (uint16_t)lo;
    }
}
static inline int32_t unsym_fast(int sym, uint32_t ev) {
    int eb = EB_TAB[sym];
    int d = sym - BASE_TAB[sym];
    int neg = d & 1;
    int bucket = d >> 1;
    int a = LO_TAB[sym] + (bucket << eb) + (int)ev;
    return neg ? -a : a;
}
typedef struct { uint8_t *p; size_t n, cap; } Buf;
static void buf_init(Buf *b, size_t cap) { b->p = malloc(cap); b->n = 0; b->cap = cap; }
static void buf_push(Buf *b, uint8_t v) { if (b->n == b->cap) { b->cap = b->cap ? b->cap * 2 : 1024; b->p = realloc(b->p, b->cap); } b->p[b->n++] = v; }
static void buf_append(Buf *b, const void *d, size_t n) { while (b->n + n > b->cap) { b->cap = b->cap ? b->cap * 2 : 1024; b->p = realloc(b->p, b->cap); } memcpy(b->p + b->n, d, n); b->n += n; }
static void put_u16(Buf *b, uint16_t v) { buf_push(b, v & 255); buf_push(b, v >> 8); }
static void put_u32(Buf *b, uint32_t v) { put_u16(b, v & 65535); put_u16(b, v >> 16); }
static void put_u64(Buf *b, uint64_t v) { put_u32(b, (uint32_t)v); put_u32(b, (uint32_t)(v >> 32)); }
static uint16_t rd_u16(const uint8_t *d, size_t at) { return d[at] | (d[at+1] << 8); }
static uint32_t rd_u32(const uint8_t *d, size_t at) { return rd_u16(d, at) | ((uint32_t)rd_u16(d, at+2) << 16); }
static uint64_t rd_u64(const uint8_t *d, size_t at) { return rd_u32(d, at) | ((uint64_t)rd_u32(d, at+4) << 32); }
static int16_t rd_i16(const uint8_t *d, size_t at) { return (int16_t)rd_u16(d, at); }

// RLE zeros encode/decode
static void rle_encode(const uint8_t *src, size_t n, Buf *out) {
    size_t i = 0;
    while (i < n) {
        if (src[i] == 0) {
            size_t j = i; while (j < n && src[j] == 0 && j - i < 255) j++;
            buf_push(out, 0); buf_push(out, (uint8_t)(j - i)); i = j;
        } else { buf_push(out, src[i]); i++; }
    }
}
static int rle_decode(const uint8_t *src, size_t n, uint8_t *dst, size_t dn) {
    size_t i = 0, o = 0;
    while (i < n) {
        uint8_t v = src[i++];
        if (v == 0) { if (i >= n) return -1; size_t run = src[i++]; if (o + run > dn) return -1; memset(dst + o, 0, run); o += run; }
        else { if (o >= dn) return -1; dst[o++] = v; }
    }
    return o == dn ? 0 : -1;
}

// table build: from q8 + shift -> freq[ctx][sym], start[ctx][sym], lut[ctx][4096]
static void build_tables(const uint8_t *q8, const uint8_t *shifts, uint32_t *fstab, uint8_t *lut, uint8_t *lutc) {
    for (int c = 0; c < NCTX; c++) {
        int s = shifts[c];
        uint32_t f[NSYM]; uint32_t sum = 0; int maxs = -1; uint32_t maxf = 0;
        for (int i = 0; i < NSYM; i++) {
            uint32_t v = (uint32_t)q8[c * NSYM + i] << s;
            f[i] = v; sum += v;
            if (v > maxf) { maxf = v; maxs = i; }
        }
        if (sum == 0) { f[0] = TOT; sum = TOT; maxs = 0; }
        if (sum != TOT) {
            if (sum < TOT) { f[maxs] += TOT - sum; }
            else { uint32_t d = sum - TOT; if (f[maxs] > d) f[maxs] -= d; else { /* shouldn't happen */ } }
        }
        uint32_t cum = 0;
        for (int i = 0; i < NSYM; i++) {
            fstab[c * NSYM + i] = (uint32_t)f[i] | (cum << 16);
            for (uint32_t k = 0; k < f[i]; k++) lut[c * TOT + cum + k] = (uint8_t)i;
            cum += f[i];
        }
        uint32_t sym = 0;
        for (int b = 0; b < LUT_NB; b++) {
            uint32_t slot = (uint32_t)b << LUT_SHIFT;
            while (sym + 1 < NSYM && (fstab[c * NSYM + sym] & 0xffff) + (fstab[c * NSYM + sym] >> 16) <= slot) sym++;
            lutc[c * LUT_NB + b] = (uint8_t)sym;
        }
    }
}

typedef struct {
    uint8_t *raw; size_t raw_len;
    uint64_t n_reads;
    size_t *meta_off, *samp_off; uint32_t *nsamp;
    int has_header;
} Parsed;
static int parse_ontr(const uint8_t *raw, size_t raw_len, Parsed *p) {
    p->raw = (uint8_t *)raw; p->raw_len = raw_len; p->has_header = 0; p->n_reads = 0;
    if (raw_len >= 16 && raw[0]=='O' && raw[1]=='N' && raw[2]=='T' && raw[3]=='R' && rd_u32(raw,4)==1) {
        p->has_header = 1; p->n_reads = rd_u64(raw, 8);
    } else return -1;
    p->meta_off = malloc(sizeof(size_t) * (p->n_reads + 1));
    p->samp_off = malloc(sizeof(size_t) * (p->n_reads + 1));
    p->nsamp = malloc(sizeof(uint32_t) * (p->n_reads + 1));
    size_t pos = 16;
    for (uint64_t r = 0; r < p->n_reads; r++) {
        if (pos + 54 > raw_len) return -1;
        uint32_t n = rd_u32(raw, pos + 50);
        if (pos + 54 + (size_t)n * 2 > raw_len) return -1;
        p->meta_off[r] = pos; p->samp_off[r] = pos + 54; p->nsamp[r] = n;
        pos += 54 + (size_t)n * 2;
    }
    if (pos != raw_len) return -1;
    return 0;
}
static void read_sigma(const int16_t *s, uint32_t n, uint8_t *sq_out, int32_t *mean_out) {
    int64_t sum = 0; for (uint32_t i = 0; i < n; i++) sum += s[i];
    int64_t mean_i = n ? sum / (int64_t)n : 0;
    int32_t mean32 = (int32_t)(mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i);
    *mean_out = mean32;
    uint32_t hist[1024]; memset(hist, 0, sizeof(hist)); uint32_t total_d2 = 0;
    if (n >= 3) {
        uint64_t span = n - 2; uint64_t step = span > 8192 ? span / 8192 : 1;
        for (uint64_t j = 2; j < n; j += step) {
            int32_t d2 = (int32_t)s[j] - 2*(int32_t)s[j-1] + (int32_t)s[j-2];
            int32_t a = d2 < 0 ? -d2 : d2; uint64_t b = a > 1023 ? 1023 : (uint64_t)a;
            hist[b]++; total_d2++;
        }
    }
    uint32_t med = 0;
    if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
    uint32_t sq0 = (med * 2421 + 500) / 1000;
    *sq_out = (uint8_t)(sq0 < 1 ? 1 : sq0 > 255 ? 255 : sq0);
}

// Predictor step macro-ish: given state and x, returns ri, ctx, sym, eb, ev and updates state.

typedef struct { int32_t sq, mean, T, ramp, inv_ramp, kmult; int32_t wtab[512]; int32_t k0tab[64]; } RParams;
static inline void rparams_init(RParams *rp, int32_t sq, int32_t mean) {
    rp->sq = sq; rp->mean = mean;
    rp->T = ((sq * 99 + 80) / 160 * TM + 128) >> 8;
    int32_t r0 = (sq * 3 + 5) / 10; r0 = (r0 * RM + 128) >> 8; rp->ramp = r0 < 1 ? 1 : r0;
    rp->inv_ramp = 32768 / rp->ramp;
    int32_t km = 256 + BETA * (sq - 48); if (km < 128) km = 128; if (km > 512) km = 512;
    rp->kmult = km;
    for (int i = 0; i < 512; i++) {
        int32_t a = i;
        int32_t w0 = ((a - (rp->T - rp->ramp)) * rp->inv_ramp) >> 8;
        int32_t w1 = a <= rp->T - rp->ramp ? 0 : w0;
        int32_t w = a >= rp->T + rp->ramp ? 256 : w1;
        rp->wtab[i] = w;
    }
    for (int i = 0; i < 64; i++) {
        uint64_t g = GAINS[i];
        int32_t k0 = (int32_t)(g & 4294967295ULL);
        k0 = (int32_t)(((int64_t)k0 * km) >> 8);
        k0 = (int32_t)(((int64_t)k0 * K0M) >> 8);
        rp->k0tab[i] = k0;
    }
}
typedef struct { int32_t level, prev; uint32_t age; } CState;
static inline void cstate_init(CState *cs, int32_t x0) { cs->level = x0 << 8; cs->prev = 0; cs->age = 0; }
static inline int32_t cstate_ctx(const CState *cs, const RParams *rp) { return ctx540(cs->age, cs->level, rp->mean, cs->prev, 0, 0, 0); }
static inline void cstate_update(CState *cs, const RParams *rp, int32_t x, int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    int32_t w = a < 512 ? rp->wtab[a] : 256;
    uint32_t ag32 = cs->age < 63 ? cs->age : 63;
    int32_t k0 = rp->k0tab[ag32 & 63];
    int32_t pred = cs->level;
    int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
    cs->level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
    int reset = w > 128;
    cs->age = reset ? 0 : cs->age + 1;
    cs->prev = reset ? 0 : ri;
}
static inline uint32_t chunk_start(uint32_t n, int k) {
    uint32_t base = n / NC, rem = n % NC;
    return base * (uint32_t)k + (uint32_t)(k < (int)rem ? k : (int)rem);
}
// bit writer/reader for extra bits
typedef struct { Buf *b; uint64_t acc; uint32_t nb; } BW;
static inline void bw_put(BW *w, uint32_t v, int n) {
    if (n == 0) return;
    w->acc |= ((uint64_t)v) << w->nb; w->nb += n;
    while (w->nb >= 8) { buf_push(w->b, (uint8_t)(w->acc & 255)); w->acc >>= 8; w->nb -= 8; }
}
static void bw_flush(BW *w) { if (w->nb > 0) { buf_push(w->b, (uint8_t)(w->acc & 255)); w->acc = 0; w->nb = 0; } }
typedef struct { const uint8_t *p; size_t pos; uint64_t acc; uint32_t nb; } BR;
static inline uint32_t br_get(BR *r, int n) {
    if (r->nb < 32) {
        uint64_t v = (uint64_t)r->p[r->pos] | ((uint64_t)r->p[r->pos+1] << 8) | ((uint64_t)r->p[r->pos+2] << 16) | ((uint64_t)r->p[r->pos+3] << 24);
        r->pos += 4;
        r->acc |= v << r->nb;
        r->nb += 32;
    }
    uint32_t out = (uint32_t)(r->acc & ((1ULL << n) - 1));
    r->acc >>= n; r->nb -= n;
    return out;
}

static int encode(const uint8_t *raw, size_t raw_len, Buf *out) {
    Parsed p; if (parse_ontr(raw, raw_len, &p) != 0) return -1;
    uint64_t n_reads = p.n_reads;
    uint32_t max_n = 0;
    for (uint64_t r = 0; r < n_reads; r++) if (p.nsamp[r] > max_n) max_n = p.nsamp[r];
    uint32_t *counts = calloc((size_t)NCTX * NSYM, sizeof(uint32_t));
    uint8_t *firsts = calloc((size_t)n_reads * NC * 2 + 1, 1);
    uint8_t *sigq = malloc(n_reads + 1); uint8_t *means = malloc(n_reads * 2 + 1);
    Buf extra[NC]; BW bw[NC];
    for (int k = 0; k < NC; k++) { buf_init(&extra[k], raw_len / 128 + 1024); bw[k].b = &extra[k]; bw[k].acc = 0; bw[k].nb = 0; }
    uint64_t total_samples = 0, extra_bits_total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint32_t n = p.nsamp[r];
        total_samples += n;
        const int16_t *s = (const int16_t *)(raw + p.samp_off[r]);
        if (n == 0) { sigq[r] = 1; means[r*2] = 0; means[r*2+1] = 0; continue; }
        int32_t mean32; uint8_t sq;
        read_sigma(s, n, &sq, &mean32);
        sigq[r] = sq; means[r*2] = (uint8_t)(mean32 & 255); means[r*2+1] = (uint8_t)((uint16_t)mean32 >> 8);
        RParams rp; rparams_init(&rp, sq, mean32);
        uint32_t base = n / NC, rem = n % NC;
        CState cst[NC]; uint32_t cs[NC];
        for (int k = 0; k < NC; k++) {
            cs[k] = base * (uint32_t)k + (uint32_t)(k < (int)rem ? k : (int)rem);
            uint32_t cl = base + (uint32_t)(k < (int)rem ? 1 : 0);
            if (cl > 0) {
                int16_t x0 = s[cs[k]];
                firsts[(r * NC + k) * 2] = (uint8_t)(x0 & 255); firsts[(r * NC + k) * 2 + 1] = (uint8_t)((uint16_t)x0 >> 8);
                cstate_init(&cst[k], x0);
            }
        }
        for (uint32_t i = 1; i < base; i++) {
            #pragma clang loop unroll(full)
            for (int k = 0; k < NC; k++) {
                int32_t x = s[cs[k] + i];
                int32_t ctx = cstate_ctx(&cst[k], &rp);
                int32_t pred = cst[k].level;
                int32_t ri = (((x << 8) - pred) + 128) >> 8;
                int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
                counts[(size_t)ctx * NSYM + sym]++;
                if (eb > 0) { bw_put(&bw[k], ev, eb); extra_bits_total += eb; }
                cstate_update(&cst[k], &rp, x, ri);
            }
        }
        if (base >= 1) {
            for (uint32_t k = 0; k < rem; k++) {
                int32_t x = s[cs[k] + base];
                int32_t ctx = cstate_ctx(&cst[k], &rp);
                int32_t pred = cst[k].level;
                int32_t ri = (((x << 8) - pred) + 128) >> 8;
                int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
                counts[(size_t)ctx * NSYM + sym]++;
                if (eb > 0) { bw_put(&bw[k], ev, eb); extra_bits_total += eb; }
                cstate_update(&cst[k], &rp, x, ri);
            }
        }
    }
    for (int k = 0; k < NC; k++) bw_flush(&bw[k]);
    uint8_t *q8 = calloc((size_t)NCTX * NSYM, 1); uint8_t *shifts = calloc(NCTX, 1);
    for (int c = 0; c < NCTX; c++) {
        uint32_t *row = counts + (size_t)c * NSYM;
        uint64_t total = 0; int nz = 0;
        for (int i = 0; i < NSYM; i++) if (row[i]) { total += row[i]; nz++; }
        if (total == 0) { shifts[c] = 0; continue; }
        uint32_t f[NSYM]; uint64_t rem[NSYM]; uint64_t sum = 0;
        uint64_t R = TOT - nz;
        for (int i = 0; i < NSYM; i++) {
            if (row[i]) { uint64_t prod = (uint64_t)row[i] * R; uint64_t fl = prod / total; rem[i] = prod - fl * total; f[i] = (uint32_t)(1 + fl); sum += f[i]; }
            else { f[i] = 0; rem[i] = 0; }
        }
        uint64_t left = TOT - sum;
        for (uint64_t k = 0; k < left; k++) {
            int best = -1; uint64_t bv = 0;
            for (int i = 0; i < NSYM; i++) if (row[i] && rem[i] > bv) { bv = rem[i]; best = i; }
            if (best < 0) break;
            f[best]++; rem[best] = 0;
        }
        uint32_t mx = 0; for (int i = 0; i < NSYM; i++) if (f[i] > mx) mx = f[i];
        int s = 0; while ((mx >> s) > 255) s++;
        shifts[c] = (uint8_t)s;
        for (int i = 0; i < NSYM; i++) {
            if (f[i] == 0) { q8[(size_t)c * NSYM + i] = 0; continue; }
            uint32_t v = s == 0 ? f[i] : (f[i] + (1u << (s - 1))) >> s;
            if (v < 1) v = 1; if (v > 255) v = 255;
            q8[(size_t)c * NSYM + i] = (uint8_t)v;
        }
    }
    uint32_t *fstab = malloc(sizeof(uint32_t) * NCTX * NSYM);
    uint8_t *lut = malloc((size_t)NCTX * TOT); uint8_t *lutc = malloc((size_t)NCTX * LUT_NB);
    build_tables(q8, shifts, fstab, lut, lutc);
    buf_append(out, "SLVL", 4); buf_push(out, 1); buf_push(out, p.has_header ? 1 : 0); put_u16(out, 0);
    put_u32(out, (uint32_t)n_reads); put_u64(out, raw_len); put_u64(out, total_samples);
    put_u16(out, NCTX); put_u16(out, NSYM); buf_push(out, PROB_BITS); buf_push(out, 0);
    put_u64(out, extra_bits_total);
    if (p.has_header) buf_append(out, raw, 16);
    for (uint64_t r = 0; r < n_reads; r++) buf_append(out, raw + p.meta_off[r], 54);
    buf_append(out, firsts, n_reads * NC * 2);
    buf_append(out, sigq, n_reads);
    buf_append(out, means, n_reads * 2);
    buf_append(out, shifts, NCTX);
    Buf rle; buf_init(&rle, 65536); rle_encode(q8, (size_t)NCTX * NSYM, &rle);
    put_u32(out, (uint32_t)rle.n); buf_append(out, rle.p, rle.n);
    uint32_t st[NC]; Buf lane[NC];
    for (int l = 0; l < NC; l++) { st[l] = RANS_L; buf_init(&lane[l], 1024); }
    uint16_t *ctx_buf = malloc(sizeof(uint16_t) * ((size_t)max_n + 1));
    uint8_t *sym_buf = malloc((size_t)max_n + 1);
    for (uint64_t rr = n_reads; rr > 0; rr--) {
        uint64_t r = rr - 1;
        uint32_t n = p.nsamp[r];
        if (n <= 1) continue;
        const int16_t *s = (const int16_t *)(raw + p.samp_off[r]);
        int32_t mean32 = (int16_t)rd_u16(means, r * 2);
        int32_t sq = sigq[r];
        RParams rp; rparams_init(&rp, sq, mean32);
        uint32_t base = n / NC, rem = n % NC;
        CState cst[NC]; uint32_t cs[NC];
        for (int k = 0; k < NC; k++) {
            cs[k] = base * (uint32_t)k + (uint32_t)(k < (int)rem ? k : (int)rem);
            uint32_t cl = base + (uint32_t)(k < (int)rem ? 1 : 0);
            if (cl > 0) { int16_t x0 = s[cs[k]]; cstate_init(&cst[k], x0); }
        }
        for (uint32_t i = 1; i < base; i++) {
            #pragma clang loop unroll(full)
            for (int k = 0; k < NC; k++) {
                uint32_t pos = cs[k] + i;
                int32_t x = s[pos];
                int32_t ctx = cstate_ctx(&cst[k], &rp);
                int32_t pred = cst[k].level;
                int32_t ri = (((x << 8) - pred) + 128) >> 8;
                int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
                ctx_buf[pos] = (uint16_t)ctx; sym_buf[pos] = (uint8_t)sym;
                cstate_update(&cst[k], &rp, x, ri);
            }
        }
        if (base >= 1) {
            for (uint32_t k = 0; k < rem; k++) {
                uint32_t pos = cs[k] + base;
                int32_t x = s[pos];
                int32_t ctx = cstate_ctx(&cst[k], &rp);
                int32_t pred = cst[k].level;
                int32_t ri = (((x << 8) - pred) + 128) >> 8;
                int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
                ctx_buf[pos] = (uint16_t)ctx; sym_buf[pos] = (uint8_t)sym;
                cstate_update(&cst[k], &rp, x, ri);
            }
        }
        if (base >= 1) {
            for (int k = (int)rem - 1; k >= 0; k--) {
                uint32_t pos = cs[k] + base;
                uint32_t ctx = ctx_buf[pos], sym = sym_buf[pos];
                uint32_t fc = fstab[(size_t)ctx * NSYM + sym];
                uint32_t f = fc & 0xffff, c = fc >> 16;
                uint32_t x = st[k];
                uint32_t xmax = 524288u * f;
                while (x >= xmax) { buf_push(&lane[k], (uint8_t)(x & 255)); x >>= 8; }
                uint32_t q = x / f, r2 = x - q * f;
                st[k] = (q << PROB_BITS) + r2 + c;
            }
        }
        for (uint32_t i = base; i-- > 1; ) {
            #pragma clang loop unroll(full)
            for (int k = NC - 1; k >= 0; k--) {
                uint32_t pos = cs[k] + i;
                uint32_t ctx = ctx_buf[pos], sym = sym_buf[pos];
                uint32_t fc = fstab[(size_t)ctx * NSYM + sym];
                uint32_t f = fc & 0xffff, c = fc >> 16;
                uint32_t x = st[k];
                uint32_t xmax = 524288u * f;
                while (x >= xmax) { buf_push(&lane[k], (uint8_t)(x & 255)); x >>= 8; }
                uint32_t q = x / f, r2 = x - q * f;
                st[k] = (q << PROB_BITS) + r2 + c;
            }
        }
    }
    for (int l = 0; l < NC; l++) put_u32(out, st[l]);
    for (int l = 0; l < NC; l++) put_u32(out, (uint32_t)lane[l].n);
    for (int l = 0; l < NC; l++) { for (size_t i = lane[l].n; i > 0; i--) buf_push(out, lane[l].p[i-1]); }
    for (int k = 0; k < NC; k++) put_u32(out, (uint32_t)extra[k].n);
    for (int k = 0; k < NC; k++) buf_append(out, extra[k].p, extra[k].n);
    return 0;
}

static int decode(const uint8_t *comp, size_t clen, uint64_t raw_len, Buf *out) {
    if (clen < 42) return -1;
    if (memcmp(comp, "SLVL", 4) != 0 || comp[4] != 1) return -1;
    int has_header = comp[5] & 1;
    uint64_t n_reads = rd_u32(comp, 8);
    uint64_t hdr_raw_len = rd_u64(comp, 12);
    uint64_t total_samples = rd_u64(comp, 20);
    uint64_t nctx = rd_u16(comp, 28), nsym = rd_u16(comp, 30);
    if (nctx != NCTX || nsym != NSYM || comp[32] != PROB_BITS) return -1;
    if (hdr_raw_len != raw_len) return -1;
    uint64_t extra_bits_total = rd_u64(comp, 34);
    size_t pos = 42;
    if (has_header) { if (pos + 16 > clen) return -1; buf_append(out, comp + pos, 16); pos += 16; }
    size_t meta_off = pos; if (pos + n_reads * 54 > clen) return -1; pos += n_reads * 54;
    size_t firsts_off = pos; if (pos + n_reads * NC * 2 > clen) return -1; pos += n_reads * NC * 2;
    size_t sigq_off = pos; if (pos + n_reads > clen) return -1; pos += n_reads;
    size_t means_off = pos; if (pos + n_reads * 2 > clen) return -1; pos += n_reads * 2;
    if (pos + NCTX + 4 > clen) return -1;
    uint8_t *shifts = malloc(NCTX); memcpy(shifts, comp + pos, NCTX); pos += NCTX;
    uint32_t rle_len = rd_u32(comp, pos); pos += 4;
    if (pos + rle_len > clen) return -1;
    uint8_t *q8 = malloc((size_t)NCTX * NSYM);
    if (rle_decode(comp + pos, rle_len, q8, (size_t)NCTX * NSYM) != 0) return -1;
    pos += rle_len;
    uint32_t *fstab = malloc(sizeof(uint32_t) * NCTX * NSYM);
    uint8_t *lut = malloc((size_t)NCTX * TOT); uint8_t *lutc = malloc((size_t)NCTX * LUT_NB);
    build_tables(q8, shifts, fstab, lut, lutc);
    if (pos + 4 * NC + 4 * NC > clen) return -1;
    uint32_t st[NC]; uint32_t lane_len[NC];
    for (int l = 0; l < NC; l++) st[l] = rd_u32(comp, pos + 4 * l);
    pos += 4 * NC;
    for (int l = 0; l < NC; l++) lane_len[l] = rd_u32(comp, pos + 4 * l);
    pos += 4 * NC;
    const uint8_t *lane_p[NC]; size_t lane_pos[NC];
    for (int l = 0; l < NC; l++) {
        if (pos + lane_len[l] > clen) return -1;
        uint8_t *pad = malloc((size_t)lane_len[l] + 8);
        memcpy(pad, comp + pos, lane_len[l]); memset(pad + lane_len[l], 0, 8);
        lane_p[l] = pad; lane_pos[l] = 0; pos += lane_len[l];
    }
    uint32_t extra_len[NC];
    for (int k = 0; k < NC; k++) { if (pos + 4 > clen) return -1; extra_len[k] = rd_u32(comp, pos); pos += 4; }
    BR br[NC];
    for (int k = 0; k < NC; k++) {
        if (pos + extra_len[k] > clen) return -1;
        uint8_t *pad = malloc((size_t)extra_len[k] + 8);
        memcpy(pad, comp + pos, extra_len[k]); memset(pad + extra_len[k], 0, 8);
        br[k].p = pad; br[k].pos = 0; br[k].acc = 0; br[k].nb = 0; pos += extra_len[k];
    }
    for (uint64_t r = 0; r < n_reads; r++) {
        buf_append(out, comp + meta_off + r * 54, 54);
        uint32_t n = rd_u32(comp, meta_off + r * 54 + 50);
        if (n == 0) continue;
        int32_t sq = comp[sigq_off + r];
        int32_t mean32 = (int16_t)rd_u16(comp, means_off + r * 2);
        RParams rp; rparams_init(&rp, sq, mean32);
        size_t sbase = out->n;
        while (out->n + (size_t)n * 2 > out->cap) { out->cap = out->cap ? out->cap * 2 : 1024; out->p = realloc(out->p, out->cap); }
        out->n += (size_t)n * 2;
        uint32_t base = n / NC, rem = n % NC;
        CState cst[NC]; uint32_t cs[NC];
        for (int k = 0; k < NC; k++) {
            cs[k] = base * (uint32_t)k + (uint32_t)(k < (int)rem ? k : (int)rem);
            uint32_t cl = base + (uint32_t)(k < (int)rem ? 1 : 0);
            if (cl > 0) {
                int16_t x0 = (int16_t)rd_u16(comp, firsts_off + (r * NC + k) * 2);
                cstate_init(&cst[k], x0);
                size_t o = sbase + (size_t)cs[k] * 2;
                out->p[o] = (uint8_t)(x0 & 255); out->p[o + 1] = (uint8_t)((uint16_t)x0 >> 8);
            }
        }
        for (uint32_t i = 1; i < base; i++) {
            #pragma clang loop unroll(full)
            for (int k = 0; k < NC; k++) {
                uint32_t x = st[k];
                uint32_t slot = x & (TOT - 1);
                int32_t ctx = cstate_ctx(&cst[k], &rp);
                uint32_t sym = lut[(size_t)ctx * TOT + slot];
                uint32_t fc = fstab[(size_t)ctx * NSYM + sym];
                uint32_t f = fc & 0xffff, c = fc >> 16;
                x = f * (x >> PROB_BITS) + slot - c;
                const uint8_t *lp = lane_p[k];
                uint32_t b0 = lp[0]; uint32_t t0 = x < RANS_L; x = t0 ? ((x << 8) | b0) : x; lp += t0;
                uint32_t b1 = lp[0]; uint32_t t1 = x < RANS_L; x = t1 ? ((x << 8) | b1) : x; lp += t1;
                lane_p[k] = lp;
                st[k] = x;
                int eb = EB_TAB[sym];
                uint32_t ev = br_get(&br[k], eb);
                int32_t ri = unsym_fast((int)sym, ev);
                int32_t pred = cst[k].level;
                int32_t frac = pred & 255;
                int32_t xv = (pred >> 8) + ri + (frac > 128 ? 1 : 0);
                size_t o = sbase + (size_t)(cs[k] + i) * 2;
                out->p[o] = (uint8_t)(xv & 255); out->p[o + 1] = (uint8_t)((uint16_t)xv >> 8);
                cstate_update(&cst[k], &rp, xv, ri);
            }
        }
        if (base >= 1) {
            for (uint32_t k = 0; k < rem; k++) {
                uint32_t x = st[k];
                uint32_t slot = x & (TOT - 1);
                int32_t ctx = cstate_ctx(&cst[k], &rp);
                uint32_t sym = lut[(size_t)ctx * TOT + slot];
                uint32_t fc = fstab[(size_t)ctx * NSYM + sym];
                uint32_t f = fc & 0xffff, c = fc >> 16;
                x = f * (x >> PROB_BITS) + slot - c;
                const uint8_t *lp = lane_p[k];
                uint32_t b0 = lp[0]; uint32_t t0 = x < RANS_L; x = t0 ? ((x << 8) | b0) : x; lp += t0;
                uint32_t b1 = lp[0]; uint32_t t1 = x < RANS_L; x = t1 ? ((x << 8) | b1) : x; lp += t1;
                lane_p[k] = lp;
                st[k] = x;
                int eb = EB_TAB[sym];
                uint32_t ev = br_get(&br[k], eb);
                int32_t ri = unsym_fast((int)sym, ev);
                int32_t pred = cst[k].level;
                int32_t frac = pred & 255;
                int32_t xv = (pred >> 8) + ri + (frac > 128 ? 1 : 0);
                size_t o = sbase + (size_t)(cs[k] + base) * 2;
                out->p[o] = (uint8_t)(xv & 255); out->p[o + 1] = (uint8_t)((uint16_t)xv >> 8);
                cstate_update(&cst[k], &rp, xv, ri);
            }
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    init_sym_tabs();
    if (argc < 3) { fprintf(stderr, "usage: %s enc|dec in out\n", argv[0]); return 2; }
    FILE *f = fopen(argv[2], "rb"); if (!f) { perror(argv[2]); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *in = malloc(n); if (fread(in, 1, n, f) != (size_t)n) return 1; fclose(f);
    Buf out; buf_init(&out, strcmp(argv[1], "dec") == 0 ? 138208120 + 1024 : n + 1024);
    if (strcmp(argv[1], "enc") == 0) {
        if (encode(in, n, &out) != 0) { fprintf(stderr, "encode failed\n"); return 1; }
        FILE *g = fopen(argv[3], "wb"); fwrite(out.p, 1, out.n, g); fclose(g);
        printf("encoded %ld -> %zu bytes (%.5f B/sample)\n", n, out.n, (double)out.n / 69097518.0);
    } else {
        if (decode(in, n, 138208120, &out) != 0) { fprintf(stderr, "decode failed\n"); return 1; }
        FILE *g = fopen(argv[3], "wb"); fwrite(out.p, 1, out.n, g); fclose(g);
        printf("decoded %ld -> %zu bytes\n", n, out.n);
    }
    return 0;
}
