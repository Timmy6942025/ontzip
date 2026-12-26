// Context search on sig-kalman predictor residual and soft-step residual.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n); if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = (size_t)n; return b;
}
typedef struct { int16_t *s; uint32_t n; } Read;
#define MAXV 65536
static double cond_entropy(const int32_t *v, const int32_t *ctx, size_t n, int nctx) {
    uint32_t *cnt = calloc((size_t)nctx * MAXV, sizeof(uint32_t)); uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1;
        cnt[(size_t)c * MAXV + x]++; tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[(size_t)c * MAXV + i]) { double p = (double)cnt[(size_t)c * MAXV + i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    free(cnt); free(tot);
    return h / n;
}
static const uint64_t GAINS[64] = {
25769839492,51539635487,85899371113,120259108422,154618846371,188978584576,219043355589,253403093941,283467865014,313532636094,343597407177,377957145557,403726949345,433791720430,463856491514,493921262598,523986033682,549755837470,579820608554,605590412342,635655183425,661424987212,687194791000,712964594787,738734398574,764504202360,790274006147,816043809933,837518646423,863288450210,884763286699,910533090485,932007926975,953482763464,974957599953,996432436442,1017907272931,1039382109420,1060856945908,1078036815100,1099511651588,1116691520780,1133871389972,1155346226460,1172526095651,1189705964842,1206885834033,1219770735928,1236950605119,1254130474309,1267015376204,1284195245394,1297080147288,1309965049182,1322849951076,1340029820265,1352914722159,1361504656756,1374389558649,1387274460542,1400159362435,1408749297032,1421634198924,1430224133521};
static int bucket_abs(int32_t r, int nb) {
    int a = r < 0 ? -r : r;
    static const int th[16] = {0,1,2,3,5,8,12,18,27,40,60,90,135,200,300,100000};
    int b = 0; while (b < nb - 1 && a >= th[b+1]) b++;
    return b;
}
static int bucket_age(int d) {
    if (d < 1) return 0; if (d < 2) return 1; if (d < 4) return 2; if (d < 8) return 3;
    if (d < 16) return 4; if (d < 32) return 5; if (d < 64) return 6; if (d < 128) return 7; return 8;
}
static int bucket_sigma(double sig) {
    if (sig < 10.5) return 0; if (sig < 11.5) return 1; if (sig < 12.5) return 2; if (sig < 14.0) return 3; return 4;
}
static int bucket_vol(int v) {
    if (v < 20) return 0; if (v < 32) return 1; if (v < 48) return 2; if (v < 72) return 3; if (v < 112) return 4; if (v < 180) return 5; return 6;
}
static int bucket_slope(int sl) { // slope in Q8 units per sample
    if (sl < -64) return 0; if (sl < -16) return 1; if (sl < 0) return 2; if (sl < 16) return 3; if (sl < 64) return 4; return 5;
}
static int bucket_lvl(int lv_minus_mean) {
    if (lv_minus_mean < -64) return 0; if (lv_minus_mean < -16) return 1; if (lv_minus_mean < 0) return 2; if (lv_minus_mean < 16) return 3; if (lv_minus_mean < 64) return 4; return 5;
}
typedef struct { int32_t res; int32_t prev; int32_t age; int32_t vol_q; int32_t slope; int32_t lvl_d; int32_t sigq; int32_t prev2; int32_t step_age; } S;
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    Read *reads = malloc(sizeof(Read) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16 + 34;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        reads[r].s = (int16_t *)(buf + pos); reads[r].n = ns; pos += (size_t)ns * 2; total += ns;
    }
    S *st = malloc(sizeof(S) * total);
    int32_t *res = malloc(sizeof(int32_t) * total);
    int32_t *ctx = malloc(sizeof(int32_t) * total);
    size_t k = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        uint32_t hist[1024]; memset(hist, 0, sizeof(hist)); uint32_t total_d2 = 0;
        if (n >= 3) {
            uint32_t span = n - 2; uint32_t step = span > 8192 ? span / 8192 : 1;
            for (uint32_t j = 2; j < n; j += step) {
                int32_t d2 = (int32_t)s[j] - 2 * (int32_t)s[j-1] + (int32_t)s[j-2];
                int32_t a = d2 < 0 ? -d2 : d2; if (a > 1023) a = 1023;
                hist[a]++; total_d2++;
            }
        }
        uint32_t med = 0;
        if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
        uint32_t sq0 = (med * 2421 + 500) / 1000; int sq = sq0 < 1 ? 1 : sq0 > 255 ? 255 : (int)sq0;
        int T = (sq * 99 + 80) / 160; int ramp0 = (sq * 3 + 5) / 10; int ramp = ramp0 < 1 ? 1 : ramp0; int inv_ramp = 32768 / ramp;
        int t_lo = T - ramp, t_hi = T + ramp;
        int level = (int)s[0] << 8, slope = 0, age = 0, prev = 0, prev2 = 0, step_age = 0;
        double vol = 0;
        // read mean
        int64_t sum = 0; for (uint32_t i = 0; i < n; i++) sum += s[i];
        int mean = (int)(sum / n);
        int sigq = bucket_sigma(sq / 4.0);
        for (uint32_t i = 1; i < n; i++) {
            int x = s[i];
            int pred = level + slope;
            int rr = (x << 8) - pred;
            int ri = (rr + 128) >> 8;
            res[k + i] = ri;
            st[k + i].res = ri; st[k + i].prev = prev; st[k + i].age = age; st[k + i].vol_q = (int)(vol * 4.0);
            st[k + i].slope = slope; st[k + i].lvl_d = (level >> 8) - mean; st[k + i].sigq = sigq; st[k + i].prev2 = prev2; st[k + i].step_age = step_age;
            int a = ri < 0 ? -ri : ri;
            int w = a <= t_lo ? 0 : a >= t_hi ? 256 : ((a - t_lo) * inv_ramp) >> 8;
            int ag = age < 63 ? age : 63;
            uint64_t g = GAINS[ag];
            int k0 = (int)(int32_t)(g & 4294967295u), k1 = (int)(int32_t)(g >> 32);
            int lvl_u = pred + (int)(((int64_t)rr * k0) >> 16);
            int slp_u = slope + (int)(((int64_t)rr * k1) >> 16);
            level = (int)(((int64_t)(256 - w) * lvl_u + (int64_t)w * (x << 8)) >> 8);
            slope = (int)(((int64_t)(256 - w) * slp_u) >> 8);
            if (w > 128) { age = 0; prev = 0; prev2 = 0; step_age = 0; } else { age++; prev2 = prev; prev = ri; step_age++; }
            vol = 0.9 * vol + 0.1 * fabs((double)ri);
        }
        res[k] = 0; memset(&st[k], 0, sizeof(S)); st[k].sigq = sigq;
        k += n;
    }
    printf("H0=%.4f\n", cond_entropy(res, ctx, total, 1)); fflush(stdout);
    // individual contexts
    for (size_t i = 0; i < total; i++) ctx[i] = bucket_lvl(st[i].lvl_d);
    printf("lvl(6) alone: %.4f\n", cond_entropy(res, ctx, total, 6)); fflush(stdout);
    for (size_t i = 0; i < total; i++) ctx[i] = bucket_vol(st[i].vol_q);
    printf("vol(7) alone: %.4f\n", cond_entropy(res, ctx, total, 7)); fflush(stdout);
    for (size_t i = 0; i < total; i++) ctx[i] = bucket_age(st[i].age);
    printf("age(9) alone: %.4f\n", cond_entropy(res, ctx, total, 9)); fflush(stdout);
    for (size_t i = 0; i < total; i++) ctx[i] = bucket_abs(st[i].prev, 15);
    printf("prev(15) alone: %.4f\n", cond_entropy(res, ctx, total, 15)); fflush(stdout);
    // finer lvl buckets: 10
    int32_t *lv10 = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) {
        int d = st[i].lvl_d;
        lv10[i] = d < -100 ? 0 : d < -50 ? 1 : d < -25 ? 2 : d < -10 ? 3 : d < 0 ? 4 : d < 10 ? 5 : d < 25 ? 6 : d < 50 ? 7 : d < 100 ? 8 : 9;
    }
    for (size_t i = 0; i < total; i++) ctx[i] = (bucket_abs(st[i].prev, 15) * 7 + bucket_vol(st[i].vol_q)) * 9 + bucket_age(st[i].age);
    printf("B prev*vol*age=945: %.4f\n", cond_entropy(res, ctx, total, 945)); fflush(stdout);
    for (size_t i = 0; i < total; i++) ctx[i] = ((bucket_abs(st[i].prev, 15) * 7 + bucket_vol(st[i].vol_q)) * 9 + bucket_age(st[i].age)) * 10 + lv10[i];
    printf("B*lvl10=9450: %.4f\n", cond_entropy(res, ctx, total, 9450)); fflush(stdout);
    for (size_t i = 0; i < total; i++) ctx[i] = ((bucket_abs(st[i].prev, 15) * 7 + bucket_vol(st[i].vol_q)) * 10 + lv10[i]) * 5 + st[i].sigq;
    printf("prev*vol*lvl10*sigma=5250: %.4f\n", cond_entropy(res, ctx, total, 5250)); fflush(stdout);
    for (size_t i = 0; i < total; i++) ctx[i] = ((bucket_abs(st[i].prev, 15) * 9 + bucket_age(st[i].age)) * 10 + lv10[i]) * 5 + st[i].sigq;
    printf("prev*age*lvl10*sigma=6750: %.4f\n", cond_entropy(res, ctx, total, 6750)); fflush(stdout);
    // finer prev buckets: 20
    int32_t *pb20 = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) {
        int a = st[i].prev < 0 ? -st[i].prev : st[i].prev;
        int b = 0;
        static const int th[20] = {0,1,2,3,4,5,6,8,10,12,15,18,22,27,33,40,50,64,90,140};
        while (b < 19 && a >= th[b+1]) b++;
        pb20[i] = b;
    }
    for (size_t i = 0; i < total; i++) ctx[i] = ((pb20[i] * 7 + bucket_vol(st[i].vol_q)) * 9 + bucket_age(st[i].age)) * 10 + lv10[i];
    printf("prev20*vol*age*lvl10=12600: %.4f\n", cond_entropy(res, ctx, total, 12600)); fflush(stdout);
    // signed prev20 * vol * age (no lvl): 20*2*7*9 = 2520
    for (size_t i = 0; i < total; i++) {
        int sgn = st[i].prev < 0 ? 1 : 0;
        ctx[i] = ((pb20[i] * 2 + sgn) * 7 + bucket_vol(st[i].vol_q)) * 9 + bucket_age(st[i].age);
    }
    printf("signedprev20*vol*age=2520: %.4f\n", cond_entropy(res, ctx, total, 2520)); fflush(stdout);
    // prev20 * vol * age * lvl6 = 20*7*9*6 = 7560
    for (size_t i = 0; i < total; i++) ctx[i] = ((pb20[i] * 7 + bucket_vol(st[i].vol_q)) * 9 + bucket_age(st[i].age)) * 6 + bucket_lvl(st[i].lvl_d);
    printf("prev20*vol*age*lvl6=7560: %.4f\n", cond_entropy(res, ctx, total, 7560)); fflush(stdout);
    // prev15 * vol * age * lvl6 * sigma = 28350
    for (size_t i = 0; i < total; i++) ctx[i] = (((bucket_abs(st[i].prev, 15) * 7 + bucket_vol(st[i].vol_q)) * 9 + bucket_age(st[i].age)) * 6 + bucket_lvl(st[i].lvl_d)) * 5 + st[i].sigq;
    printf("prev15*vol*age*lvl6*sigma=28350: %.4f\n", cond_entropy(res, ctx, total, 28350)); fflush(stdout);
    // prev15 * vol * age * lvl6 * slope6 = 34020
    for (size_t i = 0; i < total; i++) ctx[i] = (((bucket_abs(st[i].prev, 15) * 7 + bucket_vol(st[i].vol_q)) * 9 + bucket_age(st[i].age)) * 6 + bucket_lvl(st[i].lvl_d)) * 6 + bucket_slope(st[i].slope);
    printf("prev15*vol*age*lvl6*slope6=34020: %.4f\n", cond_entropy(res, ctx, total, 34020)); fflush(stdout);
    // lvl6 * age * vol * sigma (no prev): 6*9*7*5=1890
    for (size_t i = 0; i < total; i++) ctx[i] = ((bucket_lvl(st[i].lvl_d) * 9 + bucket_age(st[i].age)) * 7 + bucket_vol(st[i].vol_q)) * 5 + st[i].sigq;
    printf("lvl6*age*vol*sigma=1890: %.4f\n", cond_entropy(res, ctx, total, 1890)); fflush(stdout);
    // lvl6 * prev15 * age * vol = 5670 (same as F)
    // check lvl bucket effect on residual mean/std
    {
        double sum[6] = {0}, sq[6] = {0}; long cnt[6] = {0};
        for (size_t i = 0; i < total; i++) { int b = bucket_lvl(st[i].lvl_d); sum[b] += res[i]; sq[b] += (double)res[i]*res[i]; cnt[b]++; }
        for (int b = 0; b < 6; b++) printf("lvl bucket %d: n=%ld mean=%.2f std=%.2f\n", b, cnt[b], sum[b]/cnt[b], sqrt(sq[b]/cnt[b] - (sum[b]/cnt[b])*(sum[b]/cnt[b])));
    }
    return 0;
}
