// CM simulation with count-based (p,count,recip) models and logistic mixing; plus tree6 ctx28350.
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
static uint16_t recip_tab[1026];
static void init_recip(int limit) {
    for (int i = 0; i <= limit; i++) recip_tab[i] = (uint16_t)(65536 / (i + 2));
}
// model: p (12-bit prob of bit=1), count
typedef struct { uint16_t p; uint16_t c; } M;
static inline void m_update(M *m, int b, int limit) {
    int p = m->p; if (p < 1) p = 1; if (p > 4095) p = 4095;
    int target = b ? 4096 : 0;
    int c = m->c;
    int np = p + ((((target - p) * (int)recip_tab[c]) + 32768) >> 16);
    if (np < 1) np = 1; if (np > 4095) np = 4095;
    m->p = (uint16_t)np;
    if (c < limit) m->c = (uint16_t)(c + 1);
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
static double sim_tree_pc(const int32_t *h, const int32_t *ctx, size_t n, int nctx, int bits, int limit) {
    int nodes = 1 << bits;
    M *m = malloc(sizeof(M) * (size_t)nodes * nctx);
    for (size_t i = 0; i < (size_t)nodes * nctx; i++) { m[i].p = 2048; m[i].c = 0; }
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int node = 1, v = h[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            M *mm = &m[(size_t)c * nodes + node];
            int p = mm->p; if (p < 1) p = 1; if (p > 4095) p = 4095;
            cost -= log2(b ? (double)p / 4096.0 : 1.0 - (double)p / 4096.0);
            m_update(mm, b, limit);
            node = (node << 1) | b;
        }
    }
    free(m);
    return cost;
}
static int16_t stretch_tab[4096];
static uint16_t squash_tab[4097]; // z in [-2048, 2048] Q8 -> p1 12-bit
static void init_tables(void) {
    for (int i = 0; i < 4096; i++) {
        double p = (i + 0.5) / 4096.0;
        double s = log(p / (1 - p)) * 256.0;
        if (s > 2047) s = 2047; if (s < -2048) s = -2048;
        stretch_tab[i] = (int16_t)lrint(s);
    }
    for (int i = 0; i <= 4096; i++) {
        double z = (i - 2048) / 256.0;
        double p = 1.0 / (1.0 + exp(-z));
        int q = (int)lrint(p * 4096.0);
        if (q < 1) q = 1; if (q > 4095) q = 4095;
        squash_tab[i] = (uint16_t)q;
    }
}
static inline int squash(int zq8) {
    int idx = zq8 + 2048;
    if (idx < 0) idx = 0; if (idx > 4096) idx = 4096;
    return squash_tab[idx];
}
// CM: models M0 node, M1 prev, M2 age, M3 vol, M4 lvl, M5 sigma; weights per node (Q16 i32)
static double sim_cm(const int32_t *h, const int32_t *cp, const int32_t *ca, const int32_t *cv, const int32_t *cl, const int32_t *cs,
                     size_t n, int bits, int limit, int lr_shift, int nmodel, int wperctx) {
    int nodes = 1 << bits;
    int nctxs[6] = {1, 15, 9, 7, 6, 5};
    const int32_t *ctxs[6] = {NULL, cp, ca, cv, cl, cs};
    M *m[6];
    for (int j = 0; j < nmodel; j++) {
        m[j] = malloc(sizeof(M) * (size_t)nodes * nctxs[j]);
        for (size_t i = 0; i < (size_t)nodes * nctxs[j]; i++) { m[j][i].p = 2048; m[j][i].c = 0; }
    }
    int nw = wperctx ? 64 * 9 : 64;
    int32_t *w = calloc((size_t)nw * nmodel, sizeof(int32_t));
    // init weights: 1/nmodel in Q16
    for (int i = 0; i < nw; i++) for (int j = 0; j < nmodel; j++) w[i * nmodel + j] = 65536 / nmodel;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int node = 1, v = h[i];
        int ab = ca[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            int st[6];
            for (int j = 0; j < nmodel; j++) {
                int c = j == 0 ? 0 : ctxs[j][i];
                M *mm = &m[j][(size_t)c * nodes + node];
                int p = mm->p; if (p < 1) p = 1; if (p > 4095) p = 4095;
                st[j] = stretch_tab[p];
            }
            int wi = (wperctx ? ab * 64 : 0) + node;
            int32_t *ww = &w[wi * nmodel];
            int64_t z = 0;
            for (int j = 0; j < nmodel; j++) z += (int64_t)ww[j] * st[j];
            int zq8 = (int)(z >> 16);
            int p1 = squash(zq8); // prob bit=1 12-bit
            cost -= log2(b ? (double)p1 / 4096.0 : 1.0 - (double)p1 / 4096.0);
            int err = (b ? 4096 : 0) - p1;
            for (int j = 0; j < nmodel; j++) {
                int64_t dw = ((int64_t)err * st[j]) >> lr_shift;
                ww[j] += (int32_t)dw;
                int c = j == 0 ? 0 : ctxs[j][i];
                M *mm = &m[j][(size_t)c * nodes + node];
                m_update(mm, b, limit);
            }
            node = (node << 1) | b;
        }
    }
    for (int j = 0; j < nmodel; j++) free(m[j]);
    free(w);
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
    int32_t *cp = malloc(sizeof(int32_t) * total), *ca = malloc(sizeof(int32_t) * total), *cv = malloc(sizeof(int32_t) * total), *cl = malloc(sizeof(int32_t) * total), *cs = malloc(sizeof(int32_t) * total);
    int32_t *c5670 = malloc(sizeof(int32_t) * total), *c28350 = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) {
        int32_t r = res[i]; u[i] = (r << 1) ^ (r >> 31);
        uint32_t v = u[i] >> 4; h[i] = v >= 63 ? 63 : (int32_t)v;
        cp[i] = bucket_abs(st[i].prev, 15); ca[i] = bucket_age(st[i].age); cv[i] = bucket_vol(st[i].vol_q);
        cl[i] = bucket_lvl(st[i].lvl_d); cs[i] = st[i].sigq;
        c5670[i] = ((cp[i] * 7 + cv[i]) * 9 + ca[i]) * 6 + cl[i];
        c28350[i] = c5670[i] * 5 + cs[i];
    }
    init_recip(1024);
    init_tables();
    if (argc > 2) total = (size_t)atol(argv[2]);
    {
        double b = sim_tree_cnt(h, c5670, total, 5670, 6, 1024);
        printf("tree6 cnt ctx5670: %.4f + 4 = %.4f\n", b/total, b/total+4); fflush(stdout);
        double a = sim_tree_pc(h, c5670, total, 5670, 6, 1024);
        printf("tree6 pc ctx5670: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
        a = sim_tree_pc(h, c28350, total, 28350, 6, 1024);
        printf("tree6 pc ctx28350: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
    }
    for (int nm = 3; nm <= 6; nm++) {
        for (int li = 0; li < 3; li++) {
            int lr_shift = li == 0 ? 14 : li == 1 ? 13 : 12;
            double a = sim_cm(h, cp, ca, cv, cl, cs, total, 6, 1024, lr_shift, nm, 0);
            printf("CM nm=%d lrshift=%d wpernode: %.4f + 4 = %.4f\n", nm, lr_shift, a/total, a/total+4); fflush(stdout);
        }
    }
    {
        double a = sim_cm(h, cp, ca, cv, cl, cs, total, 6, 1024, 13, 6, 1);
        printf("CM nm=6 lrshift=13 wperctx: %.4f + 4 = %.4f\n", a/total, a/total+4); fflush(stdout);
    }
    return 0;
}
