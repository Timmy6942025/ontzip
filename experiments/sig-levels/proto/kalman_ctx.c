// Signal E: decompose sig-kalman context gains and test richer contexts.
// Build: clang -O3 -fwrapv -o kalman_ctx kalman_ctx.c -lm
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
// context schemes: each sample gets a context id per scheme; we accumulate counts per scheme
#define NSCH 16
#define MAXCTX 8192
#define MAXV 1024
static uint32_t cnt[NSCH][MAXCTX][MAXV]; static uint32_t tot[NSCH][MAXCTX];
static double cond_ent(int sch, int nctx, size_t n) {
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[sch][c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[sch][c][i]) { double p = (double)cnt[sch][c][i]/tot[sch][c]; hc -= p*log2(p); }
        h += hc * tot[sch][c];
    }
    return h / n;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns; }
    size_t n0 = 0;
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
                int32_t a = d2 < 0 ? -d2 : d2; uint64_t b = a > 1023 ? 1023 : (uint64_t)a;
                hist[b]++; total_d2++;
            }
        }
        uint32_t med = 0;
        if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
        uint32_t sq0 = (med * 2421 + 500) / 1000;
        uint32_t sq = sq0 < 1 ? 1 : sq0 > 255 ? 255 : sq0;
        int32_t sq32 = (int32_t)sq;
        int32_t T = (sq32 * 99 + 80) / 160;
        int32_t ramp0 = (sq32 * 3 + 5) / 10;
        int32_t ramp = ramp0 < 1 ? 1 : ramp0;
        int32_t inv_ramp = 32768 / ramp;
        int32_t t_lo = T - ramp, t_hi = T + ramp;
        int32_t level = (int32_t)s0 << 8, slope = 0, prev = 0;
        uint32_t age = 0;
        int32_t act = 256; // EWMA of |ri| << 4
        for (uint32_t k = 1; k < n; k++) {
            int32_t x = s[k];
            int32_t ctx40 = ctx_of(age, level, mean32, prev);
            int32_t pred = level + slope;
            int32_t rr = (x << 8) - pred;
            int32_t ri = (rr + 128) >> 8;
            int v = ri + 512; if (v < 0) v = 0; if (v >= MAXV) v = MAXV - 1;
            int32_t a = ri < 0 ? -ri : ri;
            // components
            int32_t d = (level >> 8) - mean32;
            int32_t dc = d < -64 ? -64 : d > 63 ? 63 : d;
            int lvb = CTX_TAB[(dc + 64) & 127];
            int agb = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 8 ? 3 : age < 16 ? 4 : age < 32 ? 5 : age < 64 ? 6 : 7;
            int pab = a < 6 ? 0 : a < 12 ? 1 : a < 24 ? 2 : a < 48 ? 3 : 4;
            int psign = ri < 0 ? 1 : 0;
            int actb = act >> 4; actb = actb < 63 ? actb : 63;
            int ab = CTX_TAB[actb] ; // 0..7? CTX_TAB[0..63] is level buckets 0..5; use ACTB-like
            int sigb = sq < 30 ? 0 : sq < 45 ? 1 : sq < 60 ? 2 : 3;
            int prevsign = prev < 0 ? 1 : 0;
            int prevab = (prev < 0 ? -prev : prev); prevab = prevab < 6 ? 0 : prevab < 12 ? 1 : prevab < 24 ? 2 : prevab < 48 ? 3 : 4;
            // schemes
            int c0 = 0;
            int c1 = agb; // 8
            int c2 = lvb; // 6
            int c3 = prevab; // 5
            int c4 = prevsign; // 2
            int c5 = actb / 8; // 8
            int c6 = sigb; // 4
            int c7 = ctx40; // 40
            int c8 = ctx40 * 2 + prevsign; // 80
            int c9 = ((agb * 6 + lvb) * 5 + prevab) * 2 + prevsign; // 480
            int c10 = (((agb * 6 + lvb) * 5 + prevab) * 2 + prevsign) * 4 + sigb; // 1920
            int c11 = ((((agb * 6 + lvb) * 5 + prevab) * 2 + prevsign) * 4 + sigb) * 4 + (actb / 16); // 7680
            int sigb2 = sq < 38 ? 0 : 1;
            int actb2 = actb < 32 ? 0 : 1;
            int c12 = (((agb * 6 + lvb) * 5 + prevab) * 2 + prevsign) * 2 + sigb2; // 960
            int c13 = (((agb * 6 + lvb) * 5 + prevab) * 2 + prevsign) * 2 + actb2; // 960
            // scale bucket: predicted log-scale from features (hand formula)
            // base: age (0: big, 1: big, 2-3: medium, 4-7: small, 8+: smaller), level, prevabs, sigma, act
            int sc_q = 0;
            sc_q += agb == 0 ? 60 : agb == 1 ? 45 : agb == 2 ? 30 : agb == 3 ? 20 : agb == 4 ? 12 : agb == 5 ? 8 : agb == 6 ? 5 : 3;
            sc_q += lvb * 2;
            sc_q += prevab * 3;
            sc_q += sigb * 4;
            sc_q += (actb / 8) * 2;
            int c14 = sc_q / 8; if (c14 > 31) c14 = 31; // 32 buckets
            int c15 = sc_q / 16; if (c15 > 15) c15 = 15; // 16 buckets
            int cs[NSCH] = {c0, c1, c2, c3, c4, c5, c6, c7, c8, c9, c10, c11, c12, c13, c14, c15};
            for (int sc = 0; sc < NSCH; sc++) { cnt[sc][cs[sc]][v]++; tot[sc][cs[sc]]++; }
            n0++;
            // update
            int32_t w0 = ((a - t_lo) * inv_ramp) >> 8;
            int32_t w1 = a <= t_lo ? 0 : w0;
            int32_t w = a >= t_hi ? 256 : w1;
            uint32_t ag32 = age < 63 ? age : 63;
            uint64_t g = GAINS[ag32 & 63];
            int32_t k0 = (int32_t)(g & 4294967295ULL);
            int32_t k1 = (int32_t)(g >> 32);
            int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
            int32_t slp_u = slope + (int32_t)(((int64_t)ri * (int64_t)k1) >> 8);
            level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
            slope = slp_u - (int32_t)(((int64_t)w * (int64_t)slp_u) >> 8);
            int reset = w > 128;
            age = reset ? 0 : age + 1;
            prev = reset ? 0 : ri;
            act += ((a << 4) - act) >> 3;
        }
    }
    printf("samples=%zu\n", n0);
    printf("H0=%.4f\n", cond_ent(0, 1, n0));
    printf("H(age8)=%.4f\n", cond_ent(1, 8, n0));
    printf("H(level6)=%.4f\n", cond_ent(2, 6, n0));
    printf("H(prevabs5)=%.4f\n", cond_ent(3, 5, n0));
    printf("H(prevsign)=%.4f\n", cond_ent(4, 2, n0));
    printf("H(act8)=%.4f\n", cond_ent(5, 8, n0));
    printf("H(sigma4)=%.4f\n", cond_ent(6, 4, n0));
    printf("H(ctx40)=%.4f\n", cond_ent(7, 40, n0));
    printf("H(ctx40,sign)=%.4f\n", cond_ent(8, 80, n0));
    printf("H(age,level,prevabs,sign)=%.4f\n", cond_ent(9, 480, n0));
    printf("H(+sigma)=%.4f\n", cond_ent(10, 1920, n0));
    printf("H(+sigma,act)=%.4f\n", cond_ent(11, 7680, n0));
    printf("H(age,level,prevabs,sign,sigma2)=%.4f\n", cond_ent(12, 960, n0));
    printf("H(age,level,prevabs,sign,act2)=%.4f\n", cond_ent(13, 960, n0));
    printf("H(scale32)=%.4f\n", cond_ent(14, 32, n0));
    printf("H(scale16)=%.4f\n", cond_ent(15, 16, n0));
    return 0;
}
