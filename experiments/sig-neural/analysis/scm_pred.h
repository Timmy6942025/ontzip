// SCM1 predictor port + residual entropy analysis.
#include "common.h"

static const uint64_t ST_GAINS[64] = {25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL, 283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL, 523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL, 738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL, 932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL, 1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL, 1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL, 1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL};
static const uint8_t ST_LV_TAB[64] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5};

static uint64_t isqrt64(uint64_t v) {
    if (v == 0) return 0;
    uint64_t x = v, y = (x + 1) / 2;
    while (y < x) { x = y; y = (x + v / x) / 2; }
    return x;
}

typedef struct { uint8_t sq; int32_t mean; uint16_t stdq; } ReadSigma;

static ReadSigma read_sigma(const int16_t *s, uint32_t n) {
    int64_t sum = 0, sum2 = 0;
    for (uint32_t i = 0; i < n; i++) { int64_t v = s[i]; sum += v; sum2 += v * v; }
    int64_t mean_i = sum / n;
    int32_t mean32 = (int32_t)(mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i);
    int64_t var = sum2 / n - mean_i * mean_i;
    if (var < 1) var = 1;
    uint64_t sd = isqrt64((uint64_t)var);
    uint16_t stdq = (uint16_t)(sd < 1 ? 1 : sd > 65535 ? 65535 : sd);
    uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    uint32_t total_d2 = 0;
    if (n >= 3) {
        uint64_t span = n - 2, step = span > 8192 ? span / 8192 : 1;
        for (uint64_t j = 2; j < n; j += step) {
            int32_t d2 = (int32_t)s[j] - 2 * (int32_t)s[j-1] + (int32_t)s[j-2];
            int32_t a = d2 < 0 ? -d2 : d2;
            hist[a > 1023 ? 1023 : a]++; total_d2++;
        }
    }
    uint32_t med = 0;
    if (total_d2 > 0) {
        uint32_t half = (total_d2 + 1) / 2, cum = 0;
        for (uint32_t b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } }
    }
    uint32_t sq0 = (med * 2421 + 500) / 1000;
    uint8_t sq = (uint8_t)(sq0 < 1 ? 1 : sq0 > 255 ? 255 : sq0);
    ReadSigma r = { sq, mean32, stdq };
    return r;
}

typedef struct {
    int32_t level, prev; uint32_t age;
    int32_t inv_std, sq, mean, T, ramp, inv_ramp, kmult;
} SPred;

static SPred pred_init(int32_t first, int32_t sq, int32_t mean, int32_t stdq) {
    int32_t t0 = (sq * 99 + 80) / 160;
    int32_t T = (t0 * 352 + 128) >> 8;
    int32_t r0 = (sq * 3 + 5) / 10;
    int32_t r1 = (r0 * 256 + 128) >> 8;
    int32_t ramp = r1 < 1 ? 1 : r1;
    int32_t inv_ramp = 32768 / ramp;
    int32_t km0 = 256 + 2 * (sq - 48);
    int32_t km = km0 < 128 ? 128 : km0 > 512 ? 512 : km0;
    int32_t inv_std = 1048576 / stdq;
    SPred p = { first << 8, 0, 0, inv_std, sq, mean, T, ramp, inv_ramp, km };
    return p;
}

static inline int32_t pred_round(const SPred *p) {
    int32_t q = p->level >> 8, f = p->level & 255;
    return q + (f > 128 ? 1 : 0);
}

static inline uint32_t ctx_of(const SPred *p) {
    int64_t d = (int64_t)(p->level >> 8) - p->mean;
    int64_t dn = (d * 16 * p->inv_std) >> 20;
    int64_t dc = dn < -32 ? -32 : dn > 31 ? 31 : dn;
    uint32_t lvb = ST_LV_TAB[(dc + 32) & 63];
    uint32_t agb = p->age < 1 ? 0 : p->age < 2 ? 1 : p->age < 3 ? 2 : p->age < 4 ? 3 : p->age < 8 ? 4 : p->age < 16 ? 5 : p->age < 32 ? 6 : p->age < 64 ? 7 : 8;
    int32_t a = p->prev < 0 ? -p->prev : p->prev;
    uint32_t pab = a < 6 ? 0 : a < 12 ? 1 : a < 24 ? 2 : a < 48 ? 3 : 4;
    uint32_t pv = p->prev < 0 ? 1 : 0;
    uint32_t s2 = p->sq < 54 ? 0 : 1;
    return ((((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + s2);
}

static inline void pred_update(SPred *p, int32_t x, int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    int32_t t_lo = p->T - p->ramp, t_hi = p->T + p->ramp;
    int32_t w0 = (int32_t)(((int64_t)(a - t_lo) * p->inv_ramp) >> 8);
    int32_t w1 = a <= t_lo ? 0 : w0;
    int32_t w = a >= t_hi ? 256 : w1;
    uint32_t ag = p->age < 63 ? p->age : 63;
    uint64_t g = ST_GAINS[ag];
    int32_t k0a = (int32_t)(g & 4294967295ULL);
    int32_t k0 = (int32_t)(((int64_t)k0a * p->kmult) >> 8);
    int32_t k0b = (int32_t)(((int64_t)k0 * 232) >> 8);
    int32_t pred = p->level;
    int32_t lvl_u = pred + (int32_t)(((int64_t)ri * k0b) >> 8);
    int32_t level = lvl_u + (int32_t)(((int64_t)w * (((int64_t)x << 8) - lvl_u)) >> 8);
    int reset = w > 32;
    p->level = level;
    p->prev = ri;
    p->age = reset ? 0 : p->age + 1;
}

static inline uint32_t sym_of(int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    uint32_t neg = ri < 0 ? 1 : 0;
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

static inline uint32_t eb_of(uint32_t sym) {
    if (sym < 7) return 0; if (sym < 31) return 1; if (sym < 47) return 2; if (sym < 63) return 3;
    if (sym < 79) return 4; if (sym < 95) return 5; if (sym < 111) return 6; if (sym < 127) return 7;
    if (sym < 143) return 8; return 32;
}

