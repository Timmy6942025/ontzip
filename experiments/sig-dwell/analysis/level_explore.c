// Analyze dwell level sequence structure: dictionary predictability, clustering, step stats.
#include "common.h"

typedef struct { uint32_t len; int32_t level; double mean; } Dwell;
static int cmp_i32(const void *a, const void *b) { int32_t x = *(const int32_t*)a, y = *(const int32_t*)b; return (x > y) - (x < y); }

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}

static double *ps1, *ps2;
static inline double sse_range(uint32_t a, uint32_t b) {
    double s = ps1[b] - ps1[a], ss = ps2[b] - ps2[a]; double n = (double)(b - a);
    return ss - s * s / n;
}
static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, Dwell *out) {
    ps1[0] = 0; ps2[0] = 0;
    for (uint32_t i = 0; i < n; i++) { double x = s[i]; ps1[i+1] = ps1[i] + x; ps2[i+1] = ps2[i] + x*x; }
    size_t nd = 0; uint32_t start = 0; double sum = s[0]; uint32_t cnt = 1; int out_cnt = 0;
    for (uint32_t i = 1; i < n; i++) {
        double mean = sum / cnt;
        if (fabs((double)s[i] - mean) > k * sigma) {
            out_cnt++;
            if (out_cnt >= m) {
                uint32_t ns = i - out_cnt + 1;
                if (ns > start) { out[nd].len = ns - start; out[nd].mean = sum / cnt; out[nd].level = (int32_t)llround(out[nd].mean); nd++; }
                start = ns; sum = 0; cnt = 0;
                for (uint32_t j = ns; j <= i; j++) { sum += s[j]; cnt++; }
                out_cnt = 0; continue;
            }
        } else out_cnt = 0;
        sum += s[i]; cnt++;
    }
    if (cnt > 0) { out[nd].len = n - start; out[nd].mean = sum / cnt; out[nd].level = (int32_t)llround(out[nd].mean); nd++; }
    for (int it = 0; it < 2; it++) {
        uint32_t pos = 0;
        for (size_t d = 0; d + 1 < nd; d++) {
            uint32_t l1 = out[d].len, l2 = out[d+1].len; uint32_t b = pos + l1;
            int best_shift = 0; double best_cost = 1e300;
            for (int sh = -6; sh <= 6; sh++) {
                int nb = (int)b + sh;
                if (nb <= (int)pos + 1 || nb >= (int)(pos + l1 + l2) - 1) continue;
                double cost = sse_range(pos, (uint32_t)nb) + sse_range((uint32_t)nb, pos + l1 + l2);
                if (cost < best_cost) { best_cost = cost; best_shift = sh; }
            }
            if (best_shift != 0) { out[d].len = (uint32_t)((int)l1 + best_shift); out[d+1].len = (uint32_t)((int)l2 - best_shift); }
            pos += out[d].len;
        }
    }
    uint32_t pos = 0;
    for (size_t d = 0; d < nd; d++) { double sm = ps1[pos + out[d].len] - ps1[pos]; out[d].mean = sm / out[d].len; out[d].level = (int32_t)llround(out[d].mean); pos += out[d].len; }
    return nd;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t maxn = 0; for (uint64_t r = 0; r < c.n_reads; r++) if (c.lens[r] > maxn) maxn = c.lens[r];
    ps1 = malloc(sizeof(double) * (maxn + 2)); ps2 = malloc(sizeof(double) * (maxn + 2));
    Dwell *dw = malloc(sizeof(Dwell) * (maxn / 2 + 8));
    // stats
    size_t nd_tot = 0;
    uint64_t dist_prev_hist[64] = {0}; // min distance to previous level, capped 63
    uint64_t dist_all_hist[64] = {0};
    uint64_t step_hist[64] = {0}; // |delta| capped 63
    uint64_t n_distinct_hist[16] = {0};
    double delta_sum = 0, delta_sq = 0, delta_abs = 0; size_t n_delta = 0;
    double sign_same = 0, sign_prev = 0;
    double level_sum = 0, level_sq = 0;
    // per-read distinct levels (rounded to nearest 1)
    for (uint64_t r = 0; r < c.n_reads; r++) {
        int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        size_t nd = segment_read(s, n, sigmas[r], 3.0, 2, dw);
        nd_tot += nd;
        // distinct levels (exact)
        int32_t *lv = malloc(sizeof(int32_t) * nd);
        for (size_t d = 0; d < nd; d++) lv[d] = dw[d].level;
        // count distinct via sort
        int32_t *tmp = malloc(sizeof(int32_t) * nd); memcpy(tmp, lv, sizeof(int32_t) * nd);
        qsort(tmp, nd, sizeof(int32_t), cmp_i32);
        size_t distinct = 0; for (size_t i = 0; i < nd; i++) if (i == 0 || tmp[i] != tmp[i-1]) distinct++;
        int nb = distinct < 16 ? (int)distinct : 15; n_distinct_hist[nb]++;
        free(tmp);
        // distance to nearest previous level (linear scan; nd can be large, use sorted prefix? simple O(nd^2) too slow for 1M dwells)
        // Instead: maintain a sorted array of seen levels with binary search (insertion into sorted array O(nd) shift, too slow for 1M).
        // Use a hash set on level value (range -32768..32767) with bitset of seen levels; nearest previous = scan outward from level until seen.
        static uint8_t seen[65536]; memset(seen, 0, sizeof(seen));
        for (size_t d = 0; d < nd; d++) {
            int lv0 = lv[d];
            int dist = 63;
            if (d > 0) {
                for (int off = 0; off < 63; off++) {
                    if (lv0 - off >= -32768 && seen[lv0 - off + 32768]) { dist = off; break; }
                    if (off > 0 && lv0 + off <= 32767 && seen[lv0 + off + 32768]) { dist = off; break; }
                }
            }
            dist_prev_hist[dist]++;
            seen[lv0 + 32768] = 1;
        }
        // distance to nearest other level (oracle dictionary): use seen array of all levels, then for each level scan outward excluding itself
        memset(seen, 0, sizeof(seen));
        for (size_t d = 0; d < nd; d++) seen[lv[d] + 32768] = 1;
        for (size_t d = 0; d < nd; d++) {
            int lv0 = lv[d]; int dist = 63;
            for (int off = 1; off < 63; off++) {
                if (lv0 - off >= -32768 && seen[lv0 - off + 32768]) { dist = off; break; }
                if (lv0 + off <= 32767 && seen[lv0 + off + 32768]) { dist = off; break; }
            }
            dist_all_hist[dist]++;
        }
        // step stats
        for (size_t d = 1; d < nd; d++) {
            int32_t dl = lv[d] - lv[d-1];
            int ad = dl < 0 ? -dl : dl;
            step_hist[ad < 63 ? ad : 63]++;
            delta_sum += dl; delta_sq += (double)dl * dl; delta_abs += ad; n_delta++;
            if (d >= 2) {
                int32_t pd = lv[d-1] - lv[d-2];
                if ((dl > 0) == (pd > 0)) sign_same++; else sign_prev++;
            }
        }
        for (size_t d = 0; d < nd; d++) { level_sum += lv[d]; level_sq += (double)lv[d]*lv[d]; }
        free(lv);
    }
    printf("dwells=%zu\n", nd_tot);
    printf("dist to nearest PREVIOUS level: <=0:%.3f <=1:%.3f <=2:%.3f <=3:%.3f <=5:%.3f <=8:%.3f <=12:%.3f <=20:%.3f <=32:%.3f >32:%.3f\n",
        (double)dist_prev_hist[0]/nd_tot, (double)(dist_prev_hist[0]+dist_prev_hist[1])/nd_tot,
        (double)(dist_prev_hist[0]+dist_prev_hist[1]+dist_prev_hist[2])/nd_tot,
        (double)(dist_prev_hist[0]+dist_prev_hist[1]+dist_prev_hist[2]+dist_prev_hist[3])/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=5;i++) t+=dist_prev_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=8;i++) t+=dist_prev_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=12;i++) t+=dist_prev_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=20;i++) t+=dist_prev_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=32;i++) t+=dist_prev_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<63;i++) t+=dist_prev_hist[i]; t;})/nd_tot);
    printf("dist to nearest OTHER level: <=0:%.3f <=1:%.3f <=2:%.3f <=3:%.3f <=5:%.3f <=8:%.3f <=12:%.3f <=20:%.3f <=32:%.3f\n",
        (double)dist_all_hist[0]/nd_tot, (double)(dist_all_hist[0]+dist_all_hist[1])/nd_tot,
        (double)(dist_all_hist[0]+dist_all_hist[1]+dist_all_hist[2])/nd_tot,
        (double)(dist_all_hist[0]+dist_all_hist[1]+dist_all_hist[2]+dist_all_hist[3])/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=5;i++) t+=dist_all_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=8;i++) t+=dist_all_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=12;i++) t+=dist_all_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=20;i++) t+=dist_all_hist[i]; t;})/nd_tot,
        (double)({uint64_t t=0; for(int i=0;i<=32;i++) t+=dist_all_hist[i]; t;})/nd_tot);
    printf("step |delta|: mean %.2f rms %.2f; <=2:%.3f <=5:%.3f <=10:%.3f <=20:%.3f <=40:%.3f <=80:%.3f >80:%.3f\n",
        delta_abs/n_delta, sqrt(delta_sq/n_delta),
        (double)({uint64_t t=0; for(int i=0;i<=2;i++) t+=step_hist[i]; t;})/n_delta,
        (double)({uint64_t t=0; for(int i=0;i<=5;i++) t+=step_hist[i]; t;})/n_delta,
        (double)({uint64_t t=0; for(int i=0;i<=10;i++) t+=step_hist[i]; t;})/n_delta,
        (double)({uint64_t t=0; for(int i=0;i<=20;i++) t+=step_hist[i]; t;})/n_delta,
        (double)({uint64_t t=0; for(int i=0;i<=40;i++) t+=step_hist[i]; t;})/n_delta,
        (double)({uint64_t t=0; for(int i=0;i<=80;i++) t+=step_hist[i]; t;})/n_delta,
        (double)({uint64_t t=0; for(int i=0;i<63;i++) t+=step_hist[i]; t;})/n_delta);
    printf("sign same as prev step: %.4f (n=%zu)\n", sign_same/(sign_same+sign_prev), (size_t)(sign_same+sign_prev));
    printf("distinct levels per read histogram: ");
    for (int i = 0; i < 16; i++) printf("%d:%llu ", i, (unsigned long long)n_distinct_hist[i]);
    printf("\n");
    return 0;
}
