// Signal E: tune sig-kalman predictor parameters (H0 + H(ctx40)).
// Build: clang -O3 -fwrapv -o kalman_tune kalman_tune.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}
static const uint64_t GAINS[64] = {25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL, 283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL, 523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL, 738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL, 932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL, 1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL, 1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL, 1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL};
static const uint8_t CTX_TAB[320] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,15,15,15,15,20,20,20,20,20,20,20,20,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,35,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static inline int32_t ctx_of(uint32_t age, int32_t level, int32_t read_mean, int32_t prev) {
    int32_t d = (level >> 8) - read_mean;
    int32_t dc = d < -64 ? -64 : d > 63 ? 63 : d;
    uint64_t lv = CTX_TAB[(dc + 64) & 127];
    if (age <= 1) return (int32_t)(age * 6 + lv);
    else if (age <= 3) return (int32_t)(12 + (lv >> 1));
    else {
        uint32_t ag32 = age < 64 ? age : 64;
        int32_t a = prev < 0 ? -prev : prev;
        int32_t ac = a > 63 ? 63 : a;
        return (int32_t)(CTX_TAB[192 + (ag32 & 127)] + CTX_TAB[128 + (ac & 63)]);
    }
}
#define MAXV 1024
#define NCTX 64
static uint32_t cnt[NCTX][MAXV]; static uint32_t tot[NCTX];
static double cond_ent(int nctx, size_t n) {
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[c][i]) { double p = (double)cnt[c][i]/tot[c]; hc -= p*log2(p); }
        h += hc * tot[c];
    }
    return h / n;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; }
    // args: k0m k1m Tm rampm sqm (Q8 multipliers, 256 = 1.0), wshape (0 linear, 1 quad, 2 hard)
    int a = 2;
    while (a + 7 < argc) {
        int k0m = atoi(argv[a]), k1m = atoi(argv[a+1]), Tm = atoi(argv[a+2]), rampm = atoi(argv[a+3]), sqm = atoi(argv[a+4]), wshape = atoi(argv[a+5]), beta_k0 = atoi(argv[a+6]), gamma_T = atoi(argv[a+7]);
        memset(cnt, 0, sizeof(cnt)); memset(tot, 0, sizeof(tot));
        static uint32_t h0[MAXV]; memset(h0, 0, sizeof(h0)); size_t n0 = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            if (n == 0) continue;
            int16_t s0 = s[0];
            int64_t sum = 0; for (uint32_t i = 0; i < n; i++) sum += s[i];
            int64_t mean_i = sum / (int64_t)n;
            int32_t mean32 = (int32_t)(mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i);
            static uint32_t hist[1024]; memset(hist, 0, sizeof(hist)); uint32_t total_d2 = 0;
            if (n >= 3) {
                uint64_t span = n - 2; uint64_t step = span > 8192 ? span / 8192 : 1;
                for (uint64_t j = 2; j < n; j += step) {
                    int32_t d2 = (int32_t)s[j] - 2*(int32_t)s[j-1] + (int32_t)s[j-2];
                    int32_t aa = d2 < 0 ? -d2 : d2; uint64_t b = aa > 1023 ? 1023 : (uint64_t)aa;
                    hist[b]++; total_d2++;
                }
            }
            uint32_t med = 0;
            if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
            uint32_t sq0 = (med * 2421 + 500) / 1000;
            sq0 = (sq0 * (uint32_t)sqm + 128) >> 8;
            uint32_t sq = sq0 < 1 ? 1 : sq0 > 255 ? 255 : sq0;
            int32_t sq32 = (int32_t)sq;
            int32_t T = (sq32 * 99 + 80) / 160;
            T = (T * Tm + 128) >> 8;
            int32_t Tbase = T;
            int32_t ramp0 = (sq32 * 3 + 5) / 10;
            ramp0 = (ramp0 * rampm + 128) >> 8;
            int32_t ramp = ramp0 < 1 ? 1 : ramp0;
            int32_t inv_ramp = 32768 / ramp;
            int32_t t_lo = T - ramp, t_hi = T + ramp;
            int32_t level = (int32_t)s0 << 8, slope = 0, prev = 0;
            uint32_t age = 0;
            for (uint32_t k = 1; k < n; k++) {
                int32_t x = s[k];
                int32_t ctx = ctx_of(age, level, mean32, prev);
                int32_t af = age == 0 ? 2 : age == 1 ? 1 : age < 4 ? 0 : age < 8 ? -1 : -2;
                int32_t T = (Tbase * (256 + gamma_T * af) + 128) >> 8;
                if (T < 1) T = 1;
                int32_t t_lo2 = T - ramp, t_hi2 = T + ramp;
                int32_t pred = level + slope;
                int32_t rr = (x << 8) - pred;
                int32_t ri = (rr + 128) >> 8;
                int v = ri + 512; if (v < 0) v = 0; if (v >= MAXV) v = MAXV - 1;
                h0[v]++; n0++;
                cnt[ctx][v]++; tot[ctx]++;
                int32_t aa = ri < 0 ? -ri : ri;
                int32_t w;
                if (wshape == 2) { w = aa >= T ? 256 : 0; }
                else {
                    int32_t w0 = ((aa - t_lo2) * inv_ramp) >> 8;
                    int32_t w1 = aa <= t_lo2 ? 0 : w0;
                    w = aa >= t_hi2 ? 256 : w1;
                    if (wshape == 1 && w > 0 && w < 256) w = (w * w) >> 8;
                }
                uint32_t ag32 = age < 63 ? age : 63;
                uint64_t g = GAINS[ag32 & 63];
                int32_t k0 = (int32_t)(g & 4294967295ULL);
                int32_t k1 = (int32_t)(g >> 32);
                k0 = (int32_t)(((int64_t)k0 * k0m) >> 8);
                k0 = (int32_t)(((int64_t)k0 * (256 + beta_k0 * (sq32 - 48))) >> 8);
                k1 = (int32_t)(((int64_t)k1 * k1m) >> 8);
                int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
                int32_t slp_u = slope + (int32_t)(((int64_t)ri * (int64_t)k1) >> 8);
                level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
                slope = slp_u - (int32_t)(((int64_t)w * (int64_t)slp_u) >> 8);
                int reset = w > 128;
                age = reset ? 0 : age + 1;
                prev = reset ? 0 : ri;
            }
        }
        double h0e = 0; for (int i = 0; i < MAXV; i++) if (h0[i]) { double p = (double)h0[i]/n0; h0e -= p*log2(p); }
        printf("k0m=%d k1m=%d Tm=%d rampm=%d sqm=%d wshape=%d beta=%d gamma=%d | H0=%.4f H(ctx40)=%.4f\n", k0m, k1m, Tm, rampm, sqm, wshape, beta_k0, gamma_T, h0e, cond_ent(40, n0));
        a += 8;
    }
    return 0;
}
