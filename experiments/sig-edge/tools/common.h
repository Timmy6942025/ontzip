// Shared helpers for Signal F analysis prototypes (C, analysis only).
#ifndef SIGEDGE_COMMON_H
#define SIGEDGE_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f);
    *out_len = (size_t)n;
    return b;
}

typedef struct {
    uint8_t *buf;
    size_t len;
    int n_reads;
    int16_t **sig;
    uint32_t *n;
    uint64_t total_samples;
} Corpus;

static Corpus load_ontr(const char *path) {
    Corpus c;
    c.buf = read_file(path, &c.len);
    uint64_t nr = 0;
    memcpy(&nr, c.buf + 8, 8);
    c.n_reads = (int)nr;
    c.sig = malloc(sizeof(int16_t *) * (size_t)nr);
    c.n = malloc(sizeof(uint32_t) * (size_t)nr);
    size_t pos = 16;
    c.total_samples = 0;
    for (uint64_t r = 0; r < nr; r++) {
        pos += 50;
        uint32_t ns;
        memcpy(&ns, c.buf + pos, 4);
        pos += 4;
        c.sig[r] = (int16_t *)(c.buf + pos);
        c.n[r] = ns;
        pos += (size_t)ns * 2;
        c.total_samples += ns;
    }
    return c;
}

static double entropy_counts(const uint32_t *cnt, int n, uint64_t total) {
    if (total == 0) return 0.0;
    double h = 0.0;
    for (int i = 0; i < n; i++) {
        if (cnt[i]) {
            double p = (double)cnt[i] / (double)total;
            h -= p * log2(p);
        }
    }
    return h;
}

static uint64_t isqrt64(uint64_t n) {
    uint64_t x = n, r = 0, b = 1ULL << 62;
    while (b > x) b >>= 2;
    while (b) {
        if (x >= r + b) { x -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

// ---- Signal A (sig-kalman) predictor, replicated exactly ----
static const uint64_t GAINS[64] = {
    25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL,
    283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL,
    523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL,
    738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL,
    932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL,
    1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL,
    1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL,
    1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL
};
static const uint8_t LVL_TAB[64] = {0,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5};
static const uint8_t MAG_TAB[64] = {0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4};

typedef struct {
    int32_t mean16;
    int32_t sigq;
    int32_t stdq;
    int32_t inv_std;
    int32_t T, ramp, inv_ramp, t_lo, t_hi;
    int32_t level, slope;
    uint32_t age;
    int32_t prev;
    int32_t stepsign;
} PredA;

static void predA_init(PredA *p, const int16_t *s, uint32_t n) {
    int64_t sum = 0;
    uint64_t sum2 = 0;
    for (uint32_t i = 0; i < n; i++) {
        int64_t v = s[i];
        sum += v;
        sum2 += (uint64_t)(v * v);
    }
    int64_t mean_i = sum / (int64_t)n;
    int64_t mc = mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i;
    p->mean16 = (int32_t)mc;
    uint64_t mean_sq = sum2 / n;
    uint64_t mu = (uint64_t)(mean_i * mean_i);
    uint64_t var = mean_sq > mu ? mean_sq - mu : 0;
    uint64_t std0 = isqrt64(var);
    p->stdq = std0 < 1 ? 1 : std0 > 65535 ? 65535 : (int32_t)std0;
    p->inv_std = 1048576 / p->stdq;
    uint32_t hist[1024];
    memset(hist, 0, sizeof(hist));
    uint32_t total_d2 = 0;
    if (n >= 3) {
        uint64_t span = n - 2;
        uint64_t step = span > 8192 ? span / 8192 : 1;
        for (uint64_t j = 2; j < n; j += step) {
            int32_t d2 = (int32_t)s[j] - 2 * (int32_t)s[j - 1] + (int32_t)s[j - 2];
            int32_t a = d2 < 0 ? -d2 : d2;
            uint32_t b = (uint32_t)(a > 1023 ? 1023 : a);
            hist[b]++;
            total_d2++;
        }
    }
    uint32_t med = 0;
    if (total_d2 > 0) {
        uint32_t half = (total_d2 + 1) / 2;
        uint32_t cum = 0;
        for (int b = 0; b < 1024; b++) {
            cum += hist[b];
            if (cum >= half) { med = (uint32_t)b; break; }
        }
    }
    uint32_t sq0 = (med * 2421 + 500) / 1000;
    p->sigq = sq0 < 1 ? 1 : sq0 > 255 ? 255 : (int32_t)sq0;
    p->T = (p->sigq * 99 + 80) / 160;
    int32_t ramp0 = (p->sigq * 3 + 5) / 10;
    p->ramp = ramp0 < 1 ? 1 : ramp0;
    p->inv_ramp = 32768 / p->ramp;
    p->t_lo = p->T - p->ramp;
    p->t_hi = p->T + p->ramp;
    p->level = (int32_t)s[0] << 8;
    p->slope = 0;
    p->age = 0;
    p->prev = 0;
    p->stepsign = 1;
}

static inline int32_t predA_ctx(const PredA *p) {
    int64_t d = (int64_t)((p->level >> 8) - p->mean16);
    int64_t dn = (d * 16 * (int64_t)p->inv_std) >> 20;
    int64_t dnc = dn < -17 ? -17 : dn > 16 ? 16 : dn;
    uint64_t lv = LVL_TAB[(dnc + 17) & 63];
    uint64_t base;
    if (p->age < 2) base = (uint64_t)p->age * 6 + lv;
    else if (p->age < 4) base = 12 + lv;
    else {
        uint64_t ao = p->age < 16 ? 0 : 1;
        int32_t a = p->prev < 0 ? -p->prev : p->prev;
        int32_t ac = a > 63 ? 63 : a;
        uint64_t mag = MAG_TAB[ac & 63];
        base = 18 + (ao * 5 + mag) * 6 + lv;
    }
    return (int32_t)(base * 2 + (p->stepsign < 0 ? 1 : 0));
}

// Returns integer residual ri and updates state.
static inline int32_t predA_step(PredA *p, int32_t x) {
    int32_t pred = p->level + p->slope;
    int32_t rr = (x << 8) - pred;
    int32_t ri = (rr + 128) >> 8;
    int32_t a = ri < 0 ? -ri : ri;
    int32_t w0 = ((a - p->t_lo) * p->inv_ramp) >> 8;
    int32_t w1 = a <= p->t_lo ? 0 : w0;
    int32_t w = a >= p->t_hi ? 256 : w1;
    uint32_t ag32 = p->age < 63 ? p->age : 63;
    uint64_t g = GAINS[ag32 & 63];
    int32_t k0 = (int32_t)(g & 4294967295ULL);
    int32_t k1 = (int32_t)(g >> 32);
    int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
    int32_t slp_u = p->slope + (int32_t)(((int64_t)ri * (int64_t)k1) >> 8);
    p->level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
    p->slope = slp_u - ((w * slp_u) >> 8);
    int reset = w > 128;
    p->age = reset ? 0 : p->age + 1;
    p->prev = reset ? 0 : ri;
    p->stepsign = reset ? (ri < 0 ? -1 : 1) : p->stepsign;
    return ri;
}

// Signal A symbol packing: sym | (extra_bits << 8) | (extra_val << 16)
static inline uint64_t sym_of(int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    uint64_t neg = ri < 0 ? 1 : 0;
    if (a <= 3) {
        return a == 0 ? 0 : (uint64_t)(1 + (a - 1) * 2) + neg;
    } else if (a < 28) {
        uint64_t d = (uint64_t)(a - 4);
        return (7 + (d >> 1) * 2 + neg) | (1ULL << 8) | ((d & 1) << 16);
    } else if (a < 60) {
        uint64_t d = (uint64_t)(a - 28);
        return (31 + (d >> 2) * 2 + neg) | (2ULL << 8) | ((d & 3) << 16);
    } else if (a < 124) {
        uint64_t d = (uint64_t)(a - 60);
        return (47 + (d >> 3) * 2 + neg) | (3ULL << 8) | ((d & 7) << 16);
    } else if (a < 252) {
        uint64_t d = (uint64_t)(a - 124);
        return (63 + (d >> 4) * 2 + neg) | (4ULL << 8) | ((d & 15) << 16);
    } else if (a < 508) {
        uint64_t d = (uint64_t)(a - 252);
        return (79 + (d >> 5) * 2 + neg) | (5ULL << 8) | ((d & 31) << 16);
    } else if (a < 1020) {
        uint64_t d = (uint64_t)(a - 508);
        return (95 + (d >> 6) * 2 + neg) | (6ULL << 8) | ((d & 63) << 16);
    } else if (a < 2044) {
        uint64_t d = (uint64_t)(a - 1020);
        return (111 + (d >> 7) * 2 + neg) | (7ULL << 8) | ((d & 127) << 16);
    } else if (a < 4092) {
        uint64_t d = (uint64_t)(a - 2044);
        return (127 + (d >> 8) * 2 + neg) | (8ULL << 8) | ((d & 255) << 16);
    } else {
        return 143ULL | (32ULL << 8) | ((uint64_t)(uint32_t)ri << 16);
    }
}

// Quantize counts to 12-bit rANS frequencies (same scheme as sig-kalman) and return
// cross-entropy bits + table bytes for one context.
static double rans_ctx_cost(const uint32_t *cnt, int nsym, int prec, double *table_bytes_out) {
    uint64_t total = 0;
    int nz = 0;
    for (int s = 0; s < nsym; s++) if (cnt[s]) { total += cnt[s]; nz++; }
    if (total == 0) { *table_bytes_out = 0; return 0.0; }
    uint64_t T = 1ULL << prec;
    uint64_t R = T - (uint64_t)nz;
    uint64_t *rem = calloc((size_t)nsym, sizeof(uint64_t));
    uint32_t *freq = calloc((size_t)nsym, sizeof(uint32_t));
    uint64_t sum = 0;
    for (int s = 0; s < nsym; s++) {
        if (cnt[s]) {
            uint64_t prod = (uint64_t)cnt[s] * R;
            uint64_t fl = prod / total;
            uint64_t r = prod - fl * total;
            uint64_t f = 1 + fl;
            freq[s] = (uint32_t)f;
            rem[s] = r;
            sum += f;
        }
    }
    uint64_t left = T - sum;
    while (left > 0) {
        int best = -1;
        uint64_t bv = 0;
        for (int s = 0; s < nsym; s++) {
            if (cnt[s] && rem[s] > bv) { bv = rem[s]; best = s; }
        }
        if (best < 0) break;
        freq[best]++;
        rem[best] = 0;
        left--;
    }
    double bits = 0.0;
    for (int s = 0; s < nsym; s++) {
        if (cnt[s]) bits += (double)cnt[s] * (-log2((double)freq[s] / (double)T));
    }
    // table bytes: 18-byte bitmap + 1 byte per nonzero freq (<255) or 3 bytes (>=255)
    double tb = 18.0;
    for (int s = 0; s < nsym; s++) if (cnt[s]) tb += freq[s] >= 255 ? 3.0 : 1.0;
    free(rem);
    free(freq);
    *table_bytes_out = tb;
    return bits;
}

#endif
