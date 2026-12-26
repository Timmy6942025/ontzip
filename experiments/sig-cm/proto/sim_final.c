// Final coding simulations on sig-kalman predictor residual: adaptive-shift tree, count tree, multisym, CM, LPC.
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
static int bucket_vol(int v) {
    if (v < 20) return 0; if (v < 32) return 1; if (v < 48) return 2; if (v < 72) return 3; if (v < 112) return 4; if (v < 180) return 5; return 6;
}
static int bucket_lvl(int d) {
    if (d < -64) return 0; if (d < -16) return 1; if (d < 0) return 2; if (d < 16) return 3; if (d < 64) return 4; return 5;
}
static int bucket_sigma(double sig) {
    if (sig < 10.5) return 0; if (sig < 11.5) return 1; if (sig < 12.5) return 2; if (sig < 14.0) return 3; return 4;
}
typedef struct { int32_t res; int32_t prev; int32_t age; int32_t vol_q; int32_t lvl_d; int32_t sigq; } S;
// adaptive-shift binary tree
static double sim_tree_shiftcnt(const int32_t *h, const int32_t *ctx, size_t n, int nctx, int bits, int maxrate) {
    int nodes = 1 << bits;
    uint16_t *p = malloc(sizeof(uint16_t) * (size_t)nodes * nctx);
    uint8_t *cnt = calloc((size_t)nodes * nctx, 1);
    for (size_t i = 0; i < (size_t)nodes * nctx; i++) p[i] = 2048;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int node = 1, v = h[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            size_t idx = (size_t)c * nodes + node;
            int pp = p[idx]; if (pp < 1) pp = 1; if (pp > 4095) pp = 4095;
            cost -= log2(b ? (double)pp / 4096.0 : 1.0 - (double)pp / 4096.0);
            int cc = cnt[idx];
            int rate = 1; int t = cc + 1; while (t > 1 && rate < maxrate) { t >>= 1; rate++; }
            int target = b ? 4096 : 0;
            p[idx] = (uint16_t)(pp + ((target - pp) >> rate));
            if (cc < 255) cnt[idx] = (uint8_t)(cc + 1);
            node = (node << 1) | b;
        }
    }
    free(p); free(cnt);
    return cost;
}
static double sim_tree_cnt(const int32_t *h, const int32_t *ctx, size_t n, int nctx, int bits, int limit) {
    int nodes = 1 << bits;
    uint16_t *m = calloc((size_t)nodes * nctx * 2, sizeof(uint16_t));
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int node = 1, v = h[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            uint16_t *mm = &m[((size_t)c * nodes + node) * 2];
            double p = ((double)mm[1] + 0.5) / ((double)mm[0] + (double)mm[1] + 1.0);
            cost -= log2(b ? p : 1.0 - p);
            mm[b]++;
            if ((int)mm[0] + (int)mm[1] >= limit) { mm[0] = (mm[0] + 1) >> 1; mm[1] = (mm[1] + 1) >> 1; }
            node = (node << 1) | b;
        }
    }
    free(m);
    return cost;
}
static double sim_multisym(const int32_t *sym, const int32_t *ctx, size_t n, int nctx, int A, int limit, int inc) {
    uint16_t *f = malloc(sizeof(uint16_t) * (size_t)nctx * A);
    uint32_t *tot = malloc(sizeof(uint32_t) * nctx);
    for (size_t i = 0; i < (size_t)nctx * A; i++) f[i] = 1;
    for (int c = 0; c < nctx; c++) tot[c] = A;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int s = sym[i]; if (s < 0) s = 0; if (s >= A) s = A - 1;
        uint16_t *fc = f + (size_t)c * A;
        cost -= log2((double)fc[s] / (double)tot[c]);
        fc[s] += inc; tot[c] += inc;
        if (tot[c] >= (uint32_t)limit) {
            uint32_t t = 0;
            for (int j = 0; j < A; j++) { fc[j] = (fc[j] + 1) >> 1; t += fc[j]; }
            tot[c] = t;
        }
    }
    free(f); free(tot);
    return cost;
}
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
        int64_t sum = 0; for (uint32_t ii = 0; ii < n; ii++) sum += s[ii];
        int mean = (int)(sum / n);
        int level = (int)s[0] << 8, slope = 0, age = 0, prev = 0;
        double vol = 0;
        int sigq = bucket_sigma(sq / 4.0);
        for (uint32_t i = 1; i < n; i++) {
            int x = s[i];
            int pred = level + slope;
            int rr = (x << 8) - pred;
            int ri = (rr + 128) >> 8;
            res[k + i] = ri;
            st[k + i].res = ri; st[k + i].prev = prev; st[k + i].age = age; st[k + i].vol_q = (int)(vol * 4.0);
            st[k + i].lvl_d = (level >> 8) - mean; st[k + i].sigq = sigq;
            int a = ri < 0 ? -ri : ri;
            int w = a <= t_lo ? 0 : a >= t_hi ? 256 : ((a - t_lo) * inv_ramp) >> 8;
            int ag = age < 63 ? age : 63;
            uint64_t g = GAINS[ag];
            int k0 = (int)(int32_t)(g & 4294967295u), k1 = (int)(int32_t)(g >> 32);
            int lvl_u = pred + (int)(((int64_t)rr * k0) >> 16);
            int slp_u = slope + (int)(((int64_t)rr * k1) >> 16);
            level = (int)(((int64_t)(256 - w) * lvl_u + (int64_t)w * (x << 8)) >> 8);
            slope = (int)(((int64_t)(256 - w) * slp_u) >> 8);
            if (w > 128) { age = 0; prev = 0; } else { age++; prev = ri; }
            vol = 0.9 * vol + 0.1 * fabs((double)ri);
        }
        res[k] = 0; memset(&st[k], 0, sizeof(S)); st[k].sigq = sigq;
        k += n;
    }
    int32_t *u = malloc(sizeof(int32_t) * total);
    int32_t *h = malloc(sizeof(int32_t) * total);
    int32_t *c945 = malloc(sizeof(int32_t) * total);
    int32_t *c5670 = malloc(sizeof(int32_t) * total);
    int32_t *c28350 = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) {
        int32_t r = res[i]; u[i] = (r << 1) ^ (r >> 31);
        uint32_t v = u[i] >> 4; h[i] = v >= 63 ? 63 : (int32_t)v;
        int pb = bucket_abs(st[i].prev, 15), vb = bucket_vol(st[i].vol_q), ab = bucket_age(st[i].age), lb = bucket_lvl(st[i].lvl_d);
        c945[i] = (pb * 7 + vb) * 9 + ab;
        c5670[i] = c945[i] * 6 + lb;
        c28350[i] = c5670[i] * 5 + st[i].sigq;
    }
    printf("H0=%.4f\n", ({ double hh=0; uint32_t *cnt=calloc(65536,4); for(size_t i=0;i<total;i++){int32_t x=res[i]+32768; if(x<0)x=0; if(x>65535)x=65535; cnt[x]++;} for(int i=0;i<65536;i++) if(cnt[i]){double p=(double)cnt[i]/total; hh-=p*log2(p);} free(cnt); hh; })); fflush(stdout);
    // tree6 variants
    {
        double a = sim_tree_cnt(h, c945, total, 945, 6, 1024);
        printf("tree6 cnt1024 ctx945: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_tree_cnt(h, c5670, total, 5670, 6, 1024);
        printf("tree6 cnt1024 ctx5670: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_tree_cnt(h, c5670, total, 5670, 6, 4096);
        printf("tree6 cnt4096 ctx5670: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_tree_shiftcnt(h, c945, total, 945, 6, 7);
        printf("tree6 shiftcnt max7 ctx945: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_tree_shiftcnt(h, c5670, total, 5670, 6, 7);
        printf("tree6 shiftcnt max7 ctx5670: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_tree_shiftcnt(h, c5670, total, 5670, 6, 6);
        printf("tree6 shiftcnt max6 ctx5670: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
    }
    // multisym variants
    {
        double a = sim_multisym(h, c945, total, 945, 64, 4096, 1);
        printf("multisym64 ctx945: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_multisym(h, c5670, total, 5670, 64, 4096, 1);
        printf("multisym64 ctx5670: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_multisym(h, c5670, total, 5670, 64, 8192, 1);
        printf("multisym64 ctx5670 lim8192: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
    }
    return 0;
}
