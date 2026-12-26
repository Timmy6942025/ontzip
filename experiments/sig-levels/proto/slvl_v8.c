// Signal E: full prototype codec (predictor + 540-ctx rANS + u8 RLE tables) for validation.
// Build: clang -O3 -fwrapv -o slvl slvl.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#ifndef CTX_MODE
#define CTX_MODE 0
#endif
#if CTX_MODE == 8
#define NCTX 156
#elif CTX_MODE == 9
#define NCTX 300
#elif CTX_MODE == 10
#define NCTX 270
#elif CTX_MODE == 11
#define NCTX 1080
#elif CTX_MODE == 2
#define NCTX 648
#else
#define NCTX 540
#endif
#define NSYM 144
#define PROB_BITS 12
#define TOT 4096
#define RANS_L 8388608u
#define NL 4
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
#define RM 320
#endif
#ifndef K0M
#define K0M 256
#endif

static const uint64_t GAINS[64] = {25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL, 283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL, 523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL, 738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL, 932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL, 1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL, 1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL, 1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL};
static const uint8_t CTX_TAB[128] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5};

static const uint8_t LV_TAB[64] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1,1,1, 2,2,2,2,2,2, 3,3,3,3,3,3, 4,4,4,4,4,4,4,4,4,4, 5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5};
static inline int32_t ctx540(uint32_t age, int32_t level, int32_t read_mean, int32_t prev, int32_t prev2, int32_t lastjump, int32_t act, int32_t inv_std, int32_t stepsign) {
    int32_t dn = (int32_t)(((int64_t)((level >> 8) - read_mean) * 16 * (int64_t)inv_std) >> 20);
    int32_t dc = dn < -32 ? -32 : dn > 31 ? 31 : dn;
    int lvb = LV_TAB[(dc + 32) & 63];
    int prevab = prev < 0 ? -prev : prev;
    int pab = prevab < 6 ? 0 : prevab < 12 ? 1 : prevab < 24 ? 2 : prevab < 48 ? 3 : 4;
    int ps = prev < 0 ? 1 : 0;
#if CTX_MODE == 8
    int base;
    if (age < 2) base = (int)age * 6 + lvb;
    else if (age < 4) base = 12 + lvb;
    else { int ao = age < 16 ? 0 : 1; base = 18 + (ao * 5 + pab) * 6 + lvb; }
    return base * 2 + (stepsign < 0 ? 1 : 0);
#elif CTX_MODE == 9
    int agb = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 16 ? 3 : 4;
    return ((agb * 6 + lvb) * 5 + pab) * 2 + ps;
#elif CTX_MODE == 10
    int agb = age < 1 ? 0 : age < 2 ? 1 : age < 3 ? 2 : age < 4 ? 3 : age < 8 ? 4 : age < 16 ? 5 : age < 32 ? 6 : age < 64 ? 7 : 8;
    return (agb * 6 + lvb) * 5 + pab;
#elif CTX_MODE == 11
    int agb = age < 1 ? 0 : age < 2 ? 1 : age < 3 ? 2 : age < 4 ? 3 : age < 8 ? 4 : age < 16 ? 5 : age < 32 ? 6 : age < 64 ? 7 : 8;
    int lj = lastjump < 0 ? -lastjump : lastjump;
    return (((agb * 6 + lvb) * 5 + pab) * 2 + ps) * 2 + (lj >= 48 ? 1 : 0);
#elif CTX_MODE == 12
    int agb = age < 1 ? 0 : age < 2 ? 1 : age < 3 ? 2 : age < 4 ? 3 : age < 8 ? 4 : age < 16 ? 5 : age < 32 ? 6 : age < 64 ? 7 : 8;
    return ((agb * 6 + lvb) * 5 + pab) * 2 + (stepsign < 0 ? 1 : 0);
#else
    int agb = age < 1 ? 0 : age < 2 ? 1 : age < 3 ? 2 : age < 4 ? 3 : age < 8 ? 4 : age < 16 ? 5 : age < 32 ? 6 : age < 64 ? 7 : 8;
    return ((agb * 6 + lvb) * 5 + pab) * 2 + ps;
#endif
}
static inline int sym168(int32_t ri, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= 3) { *eb = 0; *ev = 0; return a == 0 ? 0 : 1 + (a - 1) * 2 + neg; }
    else if (a < 28) { int d = a - 4; *eb = 1; *ev = d & 1; return 7 + (d >> 1) * 2 + neg; }
    else if (a < 60) { int d = a - 28; *eb = 2; *ev = d & 3; return 31 + (d >> 2) * 2 + neg; }
    else if (a < 124) { int d = a - 60; *eb = 3; *ev = d & 7; return 47 + (d >> 3) * 2 + neg; }
    else if (a < 252) { int d = a - 124; *eb = 4; *ev = d & 15; return 63 + (d >> 4) * 2 + neg; }
    else if (a < 508) { int d = a - 252; *eb = 5; *ev = d & 31; return 79 + (d >> 5) * 2 + neg; }
    else if (a < 1020) { int d = a - 508; *eb = 6; *ev = d & 63; return 95 + (d >> 6) * 2 + neg; }
    else if (a < 2044) { int d = a - 1020; *eb = 7; *ev = d & 127; return 111 + (d >> 7) * 2 + neg; }
    else if (a < 4092) { int d = a - 2044; *eb = 8; *ev = d & 255; return 127 + (d >> 8) * 2 + neg; }
    else { *eb = 32; *ev = (uint32_t)ri; return 143; }
}
static inline int32_t unsym168(int sym, uint32_t ev, int eb) {
    if (sym == 143) return (int32_t)ev;
    if (sym == 0) return 0;
    if (sym <= 6) { int a = (sym - 1) / 2 + 1; int neg = (sym - 1) & 1; return neg ? -a : a; }
    int base, lo, eb2, neg;
    if (sym < 31) { base = 7; lo = 4; eb2 = 1; }
    else if (sym < 47) { base = 31; lo = 28; eb2 = 2; }
    else if (sym < 63) { base = 47; lo = 60; eb2 = 3; }
    else if (sym < 79) { base = 63; lo = 124; eb2 = 4; }
    else if (sym < 95) { base = 79; lo = 252; eb2 = 5; }
    else if (sym < 111) { base = 95; lo = 508; eb2 = 6; }
    else if (sym < 127) { base = 111; lo = 1020; eb2 = 7; }
    else { base = 127; lo = 2044; eb2 = 8; }
    int d = sym - base; neg = d & 1; int bucket = d >> 1;
    int a = lo + (bucket << eb2) + (int)ev;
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
static void build_tables(const uint8_t *q8, const uint8_t *shifts, uint16_t *freq, uint16_t *start, uint8_t *lut) {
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
            freq[c * NSYM + i] = (uint16_t)f[i];
            start[c * NSYM + i] = (uint16_t)cum;
            for (uint32_t k = 0; k < f[i]; k++) lut[c * TOT + cum + k] = (uint8_t)i;
            cum += f[i];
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
    size_t pos = 0;
    if (raw_len >= 16 && raw[0]=='O' && raw[1]=='N' && raw[2]=='T' && raw[3]=='R' && rd_u32(raw,4)==1) {
        p->has_header = 1; pos = 16;
    }
    size_t q = pos; uint64_t cnt = 0;
    while (q < raw_len) {
        if (q + 54 > raw_len) return -1;
        uint32_t n = rd_u32(raw, q + 50);
        if (q + 54 + (size_t)n * 2 > raw_len) return -1;
        q += 54 + (size_t)n * 2; cnt++;
    }
    if (q != raw_len) return -1;
    p->n_reads = cnt;
    p->meta_off = malloc(sizeof(size_t) * (p->n_reads + 1));
    p->samp_off = malloc(sizeof(size_t) * (p->n_reads + 1));
    p->nsamp = malloc(sizeof(uint32_t) * (p->n_reads + 1));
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
static void read_sigma(const int16_t *s, uint32_t n, uint8_t *sq_out, int32_t *mean_out, uint16_t *std_out) {
    int64_t sum = 0, sum2 = 0; for (uint32_t i = 0; i < n; i++) { sum += s[i]; sum2 += (int64_t)s[i] * s[i]; }
    int64_t mean_i = n ? sum / (int64_t)n : 0;
    int32_t mean32 = (int32_t)(mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i);
    *mean_out = mean32;
    int64_t var = n ? sum2 / (int64_t)n - mean_i * mean_i : 0;
    if (var < 1) var = 1;
    int64_t sd = (int64_t)sqrt((double)var);
    while ((sd + 1) * (sd + 1) <= var) sd++;
    while (sd * sd > var) sd--;
    if (sd < 1) sd = 1; if (sd > 65535) sd = 65535;
    *std_out = (uint16_t)sd;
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
typedef struct { int32_t level, slope, prev, prev2, lastjump, act, stepsign; uint32_t age; int32_t sq, mean, T, ramp, inv_ramp, kmult, inv_std; } PState;
static inline void pstate_init(PState *st, int32_t x0, int32_t sq, int32_t mean, int32_t inv_std) {
    st->level = x0 << 8; st->slope = 0; st->prev = 0; st->prev2 = 0; st->lastjump = 0; st->act = 256; st->age = 0; st->stepsign = 1;
    st->sq = sq; st->mean = mean; st->inv_std = inv_std;
    st->T = ((sq * 99 + 80) / 160 * TM + 128) >> 8;
    int32_t r0 = (sq * 3 + 5) / 10; r0 = (r0 * RM + 128) >> 8; st->ramp = r0 < 1 ? 1 : r0;
    st->inv_ramp = 32768 / st->ramp;
    int32_t km = 256 + BETA * (sq - 48); if (km < 128) km = 128; if (km > 512) km = 512;
    st->kmult = km;
}
static inline int32_t pstate_ctx(PState *st) {
    return ctx540(st->age, st->level, st->mean, st->prev, st->prev2, st->lastjump, st->act, st->inv_std, st->stepsign);
}
static inline int32_t pstate_pred(PState *st) {
    return st->level + st->slope;
}
static inline void pstate_update(PState *st, int32_t x, int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    int32_t af = st->age == 0 ? 2 : st->age == 1 ? 1 : st->age < 4 ? 0 : st->age < 8 ? -1 : -2;
    int32_t Teff = (st->T * (256 + GAMMA * af) + 128) >> 8; if (Teff < 1) Teff = 1;
    int32_t t_lo = Teff - st->ramp, t_hi = Teff + st->ramp;
    int32_t w0 = ((a - t_lo) * st->inv_ramp) >> 8;
    int32_t w1 = a <= t_lo ? 0 : w0;
    int32_t w = a >= t_hi ? 256 : w1;
    uint32_t ag32 = st->age < 63 ? st->age : 63;
    uint64_t g = GAINS[ag32 & 63];
    int32_t k0 = (int32_t)(g & 4294967295ULL);
    int32_t k1 = (int32_t)(g >> 32);
    k1 = (int32_t)(((int64_t)k1 * K1M) >> 8);
    k0 = (int32_t)(((int64_t)k0 * st->kmult) >> 8);
    k0 = (int32_t)(((int64_t)k0 * K0M) >> 8);
    int32_t pred = st->level + st->slope;
    int32_t lvl_u = pred + (int32_t)(((int64_t)ri * k0) >> 8);
    int32_t slp_u = st->slope + (int32_t)(((int64_t)ri * k1) >> 8);
    st->level = lvl_u + (int32_t)(((int64_t)w * ((x << 8) - lvl_u)) >> 8);
    st->slope = slp_u - (int32_t)(((int64_t)w * slp_u) >> 8);
    int reset = w > 128;
    if (reset) { st->lastjump = ri; st->stepsign = ri < 0 ? -1 : 1; }
    st->age = reset ? 0 : st->age + 1;
    st->prev2 = st->prev;
    st->prev = reset ? 0 : ri;
    st->act += ((a << 4) - st->act) >> 3;
}
// bit writer/reader for extra bits
typedef struct { Buf *b; uint64_t acc; uint32_t nb; } BW;
static inline void bw_put(BW *w, uint32_t v, int n) {
    if (n == 0) return;
    w->acc |= ((uint64_t)v) << w->nb; w->nb += n;
    while (w->nb >= 8) { buf_push(w->b, (uint8_t)(w->acc & 255)); w->acc >>= 8; w->nb -= 8; }
}
static void bw_flush(BW *w) { if (w->nb > 0) { buf_push(w->b, (uint8_t)(w->acc & 255)); w->acc = 0; w->nb = 0; } }
typedef struct { const uint8_t *p; size_t n, pos; uint64_t acc; uint32_t nb; } BR;
static inline uint32_t br_get(BR *r, int n) {
    if (n == 0) return 0;
    while (r->nb < (uint32_t)n) {
        uint64_t v = r->pos < r->n ? r->p[r->pos] : 0; r->pos++;
        r->acc |= v << r->nb; r->nb += 8;
    }
    uint32_t out = (uint32_t)(r->acc & ((1ULL << n) - 1));
    r->acc >>= n; r->nb -= n;
    return out;
}

static int encode(const uint8_t *raw, size_t raw_len, Buf *out) {
    Parsed p; if (parse_ontr(raw, raw_len, &p) != 0) return -1;
    uint64_t n_reads = p.n_reads;
    uint32_t *counts = calloc((size_t)NCTX * NSYM, sizeof(uint32_t));
    uint8_t *firsts = malloc(n_reads * 2 + 1); uint8_t *sigq = malloc(n_reads + 1); uint8_t *means = malloc(n_reads * 2 + 1); uint8_t *stds = malloc(n_reads * 2 + 1);
    Buf extra; buf_init(&extra, raw_len / 16 + 1024); BW bw = { &extra, 0, 0 };
    uint64_t total_samples = 0, extra_bits_total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint32_t n = p.nsamp[r];
        total_samples += n;
        const int16_t *s = (const int16_t *)(raw + p.samp_off[r]);
        if (n == 0) { firsts[r*2] = 0; firsts[r*2+1] = 0; sigq[r] = 1; means[r*2] = 0; means[r*2+1] = 0; stds[r*2] = 1; stds[r*2+1] = 0; continue; }
        int32_t mean32; uint8_t sq; uint16_t stdq;
        read_sigma(s, n, &sq, &mean32, &stdq);
        stds[r*2] = (uint8_t)(stdq & 255); stds[r*2+1] = (uint8_t)(stdq >> 8);
        firsts[r*2] = (uint8_t)(s[0] & 255); firsts[r*2+1] = (uint8_t)((uint16_t)s[0] >> 8);
        sigq[r] = sq; means[r*2] = (uint8_t)(mean32 & 255); means[r*2+1] = (uint8_t)((uint16_t)mean32 >> 8);
        PState st; pstate_init(&st, s[0], sq, mean32, (1 << 20) / (int32_t)stdq);
        for (uint32_t k = 1; k < n; k++) {
            int32_t x = s[k];
            int32_t ctx = pstate_ctx(&st);
            int32_t pred = pstate_pred(&st);
            int32_t ri = (((x << 8) - pred) + 128) >> 8;
            int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
            counts[(size_t)ctx * NSYM + sym]++;
            if (eb > 0) { bw_put(&bw, ev, eb); extra_bits_total += eb; }
            pstate_update(&st, x, ri);
        }
    }
    bw_flush(&bw);
    // normalize to 12-bit exact frequencies
    uint16_t *freq = calloc((size_t)NCTX * NSYM, sizeof(uint16_t));
    for (int c = 0; c < NCTX; c++) {
        uint32_t *row = counts + (size_t)c * NSYM;
        uint64_t total = 0; int nz = 0;
        for (int i = 0; i < NSYM; i++) if (row[i]) { total += row[i]; nz++; }
        if (total == 0) continue;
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
        for (int i = 0; i < NSYM; i++) freq[(size_t)c * NSYM + i] = (uint16_t)f[i];
    }
    uint32_t *fstab = malloc(sizeof(uint32_t) * NCTX * NSYM);
    uint8_t *lut = malloc((size_t)NCTX * TOT);
    for (int c = 0; c < NCTX; c++) {
        uint32_t cum = 0;
        for (int i = 0; i < NSYM; i++) {
            uint32_t f = freq[(size_t)c * NSYM + i];
            fstab[(size_t)c * NSYM + i] = f | (cum << 16);
            for (uint32_t k = 0; k < f; k++) lut[(size_t)c * TOT + cum + k] = (uint8_t)i;
            cum += f;
        }
    }
    // header
    buf_append(out, "SLVL", 4); buf_push(out, 1); buf_push(out, p.has_header ? 1 : 0); put_u16(out, 0);
    put_u32(out, (uint32_t)n_reads); put_u64(out, raw_len); put_u64(out, total_samples);
    put_u16(out, NCTX); put_u16(out, NSYM); buf_push(out, PROB_BITS); buf_push(out, 0);
    put_u64(out, extra_bits_total);
    if (p.has_header) buf_append(out, raw, 16);
    for (uint64_t r = 0; r < n_reads; r++) buf_append(out, raw + p.meta_off[r], 54);
    buf_append(out, firsts, n_reads * 2);
    buf_append(out, sigq, n_reads);
    buf_append(out, means, n_reads * 2);
    buf_append(out, stds, n_reads * 2);
    // tables: presence bitmap (NCTX bits) + compact sparse bitmap + u8 freq (255 escape + u16)
    for (int cb = 0; cb < (NCTX + 7) / 8; cb++) {
        uint32_t bv = 0;
        for (int bit = 0; bit < 8; bit++) {
            int c = cb * 8 + bit;
            if (c < NCTX) {
                for (int sym = 0; sym < NSYM; sym++) if (freq[(size_t)c * NSYM + sym] != 0) { bv |= 1u << bit; break; }
            }
        }
        buf_push(out, (uint8_t)bv);
    }
    for (int c = 0; c < NCTX; c++) {
        int present = 0;
        for (int sym = 0; sym < NSYM; sym++) if (freq[(size_t)c * NSYM + sym] != 0) { present = 1; break; }
        if (!present) continue;
        for (int bi = 0; bi < 18; bi++) {
            uint32_t bv = 0;
            for (int bit = 0; bit < 8; bit++) {
                int sym = bi * 8 + bit;
                if (sym < NSYM && freq[(size_t)c * NSYM + sym] != 0) bv |= 1u << bit;
            }
            buf_push(out, (uint8_t)bv);
        }
        for (int sym = 0; sym < NSYM; sym++) {
            uint32_t f = freq[(size_t)c * NSYM + sym];
            if (f != 0) {
                if (f >= 255) { buf_push(out, 255); put_u16(out, (uint16_t)f); }
                else buf_push(out, (uint8_t)f);
            }
        }
    }
    // pass 2: rANS encode per read in reverse, lanes = global residual index & 3
    // compute residual offsets per read
    uint64_t *res_off = malloc(sizeof(uint64_t) * (n_reads + 1));
    uint64_t acc = 0;
    for (uint64_t r = 0; r < n_reads; r++) { res_off[r] = acc; if (p.nsamp[r] > 0) acc += p.nsamp[r] - 1; }
    res_off[n_reads] = acc;
    uint32_t st[NL]; Buf lane[NL];
    for (int l = 0; l < NL; l++) { st[l] = RANS_L; buf_init(&lane[l], 1024); }
    uint32_t *ctx_buf = malloc(sizeof(uint32_t) * 2000000); uint8_t *sym_buf = malloc(2000000);
    for (uint64_t rr = n_reads; rr > 0; rr--) {
        uint64_t r = rr - 1;
        uint32_t n = p.nsamp[r];
        if (n <= 1) continue;
        const int16_t *s = (const int16_t *)(raw + p.samp_off[r]);
        int32_t mean32 = (int16_t)rd_u16(means, r * 2);
        int32_t sq = sigq[r];
        int32_t stdq = (int32_t)rd_u16(stds, r * 2); if (stdq < 1) stdq = 1;
        PState stp; pstate_init(&stp, s[0], sq, mean32, (1 << 20) / stdq);
        for (uint32_t k = 1; k < n; k++) {
            int32_t x = s[k];
            int32_t ctx = pstate_ctx(&stp);
            int32_t pred = pstate_pred(&stp);
            int32_t ri = (((x << 8) - pred) + 128) >> 8;
            int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
            ctx_buf[k - 1] = (uint32_t)ctx; sym_buf[k - 1] = (uint8_t)sym;
            pstate_update(&stp, x, ri);
        }
        for (uint32_t k = n - 1; k >= 1; k--) {
            uint64_t gi = res_off[r] + (k - 1);
            int l = (int)(gi & (NL - 1));
            uint32_t ctx = ctx_buf[k - 1], sym = sym_buf[k - 1];
            uint32_t fc = fstab[(size_t)ctx * NSYM + sym]; uint32_t f = fc & 0xffff, c = fc >> 16;
            uint32_t x = st[l];
            uint32_t xmax = 524288u * f;
            while (x >= xmax) { buf_push(&lane[l], (uint8_t)(x & 255)); x >>= 8; }
            uint32_t q = x / f, r2 = x - q * f;
            st[l] = (q << PROB_BITS) + r2 + c;
        }
    }
    for (int l = 0; l < NL; l++) put_u32(out, st[l]);
    for (int l = 0; l < NL; l++) put_u32(out, (uint32_t)lane[l].n);
    for (int l = 0; l < NL; l++) { for (size_t i = lane[l].n; i > 0; i--) buf_push(out, lane[l].p[i-1]); }
    put_u32(out, (uint32_t)extra.n);
    buf_append(out, extra.p, extra.n);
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
    size_t firsts_off = pos; if (pos + n_reads * 2 > clen) return -1; pos += n_reads * 2;
    size_t sigq_off = pos; if (pos + n_reads > clen) return -1; pos += n_reads;
    size_t means_off = pos; if (pos + n_reads * 2 > clen) return -1; pos += n_reads * 2;
    size_t stds_off = pos; if (pos + n_reads * 2 > clen) return -1; pos += n_reads * 2;
    uint16_t *freq = calloc((size_t)NCTX * NSYM, sizeof(uint16_t));
    if (pos + (NCTX + 7) / 8 > clen) return -1;
    uint8_t pres[(NCTX + 7) / 8]; memcpy(pres, comp + pos, (NCTX + 7) / 8); pos += (NCTX + 7) / 8;
    for (int c = 0; c < NCTX; c++) {
        if (!((pres[c >> 3] >> (c & 7)) & 1)) continue;
        if (pos + 18 > clen) return -1;
        uint8_t bm[18]; memcpy(bm, comp + pos, 18); pos += 18;
        for (int sym = 0; sym < NSYM; sym++) {
            if ((bm[sym >> 3] >> (sym & 7)) & 1) {
                if (pos >= clen) return -1;
                uint32_t f = comp[pos++];
                if (f == 255) { if (pos + 2 > clen) return -1; f = rd_u16(comp, pos); pos += 2; }
                freq[(size_t)c * NSYM + sym] = (uint16_t)f;
            }
        }
    }
    uint32_t *fstab = malloc(sizeof(uint32_t) * NCTX * NSYM);
    uint8_t *lut = malloc((size_t)NCTX * TOT);
    for (int c = 0; c < NCTX; c++) {
        uint32_t cum = 0;
        for (int i = 0; i < NSYM; i++) {
            uint32_t f = freq[(size_t)c * NSYM + i];
            fstab[(size_t)c * NSYM + i] = f | (cum << 16);
            for (uint32_t k = 0; k < f; k++) lut[(size_t)c * TOT + cum + k] = (uint8_t)i;
            cum += f;
        }
    }
    if (pos + 4 * NL + 4 * NL > clen) return -1;
    uint32_t st[NL]; uint32_t lane_len[NL];
    for (int l = 0; l < NL; l++) st[l] = rd_u32(comp, pos + 4 * l);
    pos += 4 * NL;
    for (int l = 0; l < NL; l++) lane_len[l] = rd_u32(comp, pos + 4 * l);
    pos += 4 * NL;
    const uint8_t *lane_p[NL]; size_t lane_pos[NL];
    for (int l = 0; l < NL; l++) { if (pos + lane_len[l] > clen) return -1; lane_p[l] = comp + pos; lane_pos[l] = 0; pos += lane_len[l]; }
    if (pos + 4 > clen) return -1;
    uint32_t extra_len = rd_u32(comp, pos); pos += 4;
    if (pos + extra_len > clen) return -1;
    BR br = { comp + pos, extra_len, 0, 0, 0 };
    uint64_t res_idx = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        buf_append(out, comp + meta_off + r * 54, 54);
        uint32_t n = rd_u32(comp, meta_off + r * 54 + 50);
        if (n == 0) continue;
        int16_t x0 = (int16_t)rd_u16(comp, firsts_off + r * 2);
        int32_t sq = comp[sigq_off + r];
        int32_t mean32 = (int16_t)rd_u16(comp, means_off + r * 2);
        int32_t stdq = (int32_t)rd_u16(comp, stds_off + r * 2); if (stdq < 1) stdq = 1;
        // write x0
        buf_push(out, (uint8_t)(x0 & 255)); buf_push(out, (uint8_t)((uint16_t)x0 >> 8));
        PState stp; pstate_init(&stp, x0, sq, mean32, (1 << 20) / stdq);
        for (uint32_t k = 1; k < n; k++) {
            int l = (int)(res_idx & (NL - 1));
            uint32_t x = st[l];
            uint32_t slot = x & (TOT - 1);
            // context must be computed before decoding the symbol
            int32_t ctx = ctx540(stp.age, stp.level, stp.mean, stp.prev, stp.prev2, stp.lastjump, stp.act, stp.inv_std, stp.stepsign);
            uint32_t sym = lut[(size_t)ctx * TOT + slot];
            uint32_t fc = fstab[(size_t)ctx * NSYM + sym]; uint32_t f = fc & 0xffff, c = fc >> 16;
            x = f * (x >> PROB_BITS) + slot - c;
            while (x < RANS_L) {
                uint32_t b = lane_pos[l] < lane_len[l] ? lane_p[l][lane_pos[l]++] : 0;
                x = (x << 8) | b;
            }
            st[l] = x;
            // extra bits
            int eb; uint32_t ev;
            if (sym == 143) { eb = 32; ev = br_get(&br, 32); }
            else {
                if (sym == 0) { eb = 0; ev = 0; }
                else if (sym <= 6) { eb = 0; ev = 0; }
                else if (sym < 31) { eb = 1; ev = br_get(&br, 1); }
                else if (sym < 47) { eb = 2; ev = br_get(&br, 2); }
                else if (sym < 63) { eb = 3; ev = br_get(&br, 3); }
                else if (sym < 79) { eb = 4; ev = br_get(&br, 4); }
                else if (sym < 95) { eb = 5; ev = br_get(&br, 5); }
                else if (sym < 111) { eb = 6; ev = br_get(&br, 6); }
                else if (sym < 127) { eb = 7; ev = br_get(&br, 7); }
                else { eb = 8; ev = br_get(&br, 8); }
            }
            int32_t ri = unsym168((int)sym, ev, eb);
            int32_t pred = pstate_pred(&stp);
            int32_t frac = pred & 255;
            int32_t xv = (pred >> 8) + ri + (frac > 128 ? 1 : 0);
            buf_push(out, (uint8_t)(xv & 255)); buf_push(out, (uint8_t)((uint16_t)xv >> 8));
            pstate_update(&stp, xv, ri);
            res_idx++;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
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
