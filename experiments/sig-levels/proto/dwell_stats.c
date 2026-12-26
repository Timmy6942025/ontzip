// Signal E: dwell-level dictionary and dwell-time mutual information analysis.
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
typedef struct { uint32_t start, len; double mean, slope, sigma; } Dwell;
static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, Dwell *out, size_t cap) {
    size_t nd = 0; uint32_t start = 0; double sum = s[0]; uint32_t cnt = 1; int outn = 0;
    for (uint32_t i = 1; i < n; i++) {
        double mean = sum / cnt; double r = s[i] - mean;
        if (fabs(r) > k * sigma) {
            outn++;
            if (outn >= m) {
                uint32_t ns = i - outn + 1;
                if (nd < cap) out[nd++] = (Dwell){start, ns - start, sum/cnt, 0, 0};
                start = ns; sum = 0; cnt = 0;
                for (uint32_t j = ns; j <= i; j++) { sum += s[j]; cnt++; }
                outn = 0;
            }
        } else { outn = 0; sum += s[i]; cnt++; }
    }
    if (nd < cap) out[nd++] = (Dwell){start, n - start, sum/cnt, 0, 0};
    return nd;
}
static double entropy_u32(uint32_t *v, size_t n, int maxb) {
    uint32_t *cnt = calloc(1u << maxb, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) cnt[v[i] & ((1u<<maxb)-1)]++;
    double h = 0; for (uint32_t i = 0; i < (1u<<maxb); i++) if (cnt[i]) { double p = (double)cnt[i]/n; h -= p*log2(p); }
    free(cnt); return h;
}
static double mi_u32(uint32_t *a, uint32_t *b, size_t n, int maxa, int maxb) {
    size_t sa = 1u<<maxa, sb = 1u<<maxb;
    uint32_t *cnt = calloc(sa*sb, sizeof(uint32_t)); uint32_t *ca = calloc(sa, sizeof(uint32_t)); uint32_t *cb = calloc(sb, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) { uint32_t x = a[i]&(sa-1), y = b[i]&(sb-1); cnt[x*sb+y]++; ca[x]++; cb[y]++; }
    double mi = 0;
    for (size_t x = 0; x < sa; x++) for (size_t y = 0; y < sb; y++) if (cnt[x*sb+y]) {
        double p = (double)cnt[x*sb+y]/n, px = (double)ca[x]/n, py = (double)cb[y]/n;
        mi += p * log2(p/(px*py));
    }
    free(cnt); free(ca); free(cb); return mi;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns; }
    double *rsig = malloc(sizeof(double) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        static uint32_t hist[65536]; memset(hist, 0, sizeof(hist)); uint32_t cnt = 0;
        for (uint32_t i = 2; i < n; i++) { int d = abs((int)s[i] - 2*(int)s[i-1] + (int)s[i-2]); if (d < 65536) { hist[d]++; cnt++; } }
        uint32_t acc = 0, med = 0; for (int i = 0; i < 65536; i++) { acc += hist[i]; if (acc >= cnt/2) { med = i; break; } }
        rsig[r] = med / 0.6745 / sqrt(6.0);
    }
    // collect per-read dwell lists
    size_t cap = 100000; Dwell *dw = malloc(sizeof(Dwell) * cap);
    // stats
    size_t nd_all = 0, nd_prev = 0;
    size_t near10 = 0, near15 = 0, near20 = 0, near30 = 0;
    double sum_dist = 0; size_t n_dist = 0;
    // distinct levels per read (greedy clustering within 15)
    size_t distinct_sum = 0, dwell_sum = 0;
    // MI arrays (consecutive dwell pairs)
    size_t paircap = 9000000; uint32_t *L1 = malloc(4*paircap), *L2 = malloc(4*paircap), *J1 = malloc(4*paircap), *J2 = malloc(4*paircap), *LV = malloc(4*paircap), *SG = malloc(4*paircap);
    size_t np = 0;
    // per-dwell sigma vs read sigma
    double log_sig_dwell = 0, log_sig_read = 0; size_t nsig = 0;
    // jump distribution vs dictionary
    double jump_abs_sum = 0; size_t njump = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        size_t nd = segment_read(s, n, rsig[r], 2.0, 2, dw, cap);
        // compute dwell stats
        for (size_t d = 0; d < nd; d++) {
            uint32_t st = dw[d].start, L = dw[d].len;
            double sx=0, sy=0, sxx=0, sxy=0;
            for (uint32_t j = 0; j < L; j++) { double y = s[st+j]; sx += j; sy += y; sxx += (double)j*j; sxy += j*y; }
            double den = L*sxx - sx*sx;
            double slope = den > 0 ? (L*sxy - sx*sy)/den : 0;
            double intercept = (sy - slope*sx)/L;
            double ss = 0; for (uint32_t j = 0; j < L; j++) { double e = s[st+j] - (intercept + slope*j); ss += e*e; }
            dw[d].mean = intercept + slope*(L-1)/2.0; dw[d].slope = slope; dw[d].sigma = L > 2 ? sqrt(ss/(L-2)) : 0;
            if (L >= 8) { log_sig_dwell += log2(dw[d].sigma > 1 ? dw[d].sigma : 1); log_sig_read += log2(rsig[r]); nsig++; }
        }
        // level repetition: for each dwell, nearest previous dwell mean in same read
        // use a simple grid/hash: quantize means to 1 unit, search +-30
        // For speed, keep sorted list of previous means? nd per read ~ 33k, O(nd^2) too slow. Use a hash of quantized means (bin 4 units) and search neighbors.
        // Simpler: maintain a 4096-bin histogram of means over range [0, 2048) with bin 1 unit; for each dwell search bins mean-30..mean+30 for min distance.
        static int32_t last_seen[4096]; static int32_t last_idx[4096];
        for (int i = 0; i < 4096; i++) { last_seen[i] = -1000000; last_idx[i] = -1; }
        // Actually track nearest previous mean value: store list of previous means in a vector and use a sorted array? Let's use a 2048-bin array of last mean (rounded) and search +-40.
        static int32_t bin_mean[4096]; static int32_t bin_has[4096];
        for (int i = 0; i < 4096; i++) bin_has[i] = 0;
        size_t distinct = 0;
        for (size_t d = 0; d < nd; d++) {
            int m = (int)llround(dw[d].mean);
            int b = m; if (b < 0) b = 0; if (b > 4095) b = 4095;
            if (d > 0) {
                double best = 1e9;
                int lo = b - 40; if (lo < 0) lo = 0; int hi = b + 40; if (hi > 4095) hi = 4095;
                for (int k = lo; k <= hi; k++) if (bin_has[k]) { double dist = fabs((double)bin_mean[k] - dw[d].mean); if (dist < best) best = dist; }
                if (best < 1e8) {
                    sum_dist += best; n_dist++;
                    if (best <= 10) near10++;
                    if (best <= 15) near15++;
                    if (best <= 20) near20++;
                    if (best <= 30) near30++;
                }
                nd_prev++;
            }
            if (!bin_has[b]) { bin_has[b] = 1; bin_mean[b] = m; distinct++; }
            // also mark neighbors? no
        }
        distinct_sum += distinct; dwell_sum += nd;
        // pairs for MI
        for (size_t d = 1; d < nd && np < paircap; d++) {
            uint32_t l1 = dw[d-1].len, l2 = dw[d].len;
            double j1 = dw[d].mean - dw[d-1].mean;
            L1[np] = l1 < 63 ? l1 : 63; L2[np] = l2 < 63 ? l2 : 63;
            int ja = (int)llround(fabs(j1)); J1[np] = ja < 255 ? ja : 255;
            int lv = (int)llround(dw[d].mean); LV[np] = (lv >> 4) & 255; // 16-unit buckets
            int sg = (int)llround(dw[d].sigma); SG[np] = sg < 255 ? sg : 255;
            np++;
            jump_abs_sum += fabs(j1); njump++;
        }
    }
    printf("dwells=%zu pairs=%zu\n", dwell_sum, np);
    printf("level repetition: frac nearest prev <=10: %.4f <=15: %.4f <=20: %.4f <=30: %.4f (n=%zu)\n",
        (double)near10/nd_prev, (double)near15/nd_prev, (double)near20/nd_prev, (double)near30/nd_prev, nd_prev);
    printf("mean nearest-prev distance (when <=40): %.2f\n", sum_dist/n_dist);
    printf("distinct levels (1-unit bins) per read: mean %.1f vs dwells mean %.1f -> ratio %.3f\n",
        (double)distinct_sum/n_reads, (double)dwell_sum/n_reads, (double)distinct_sum/dwell_sum);
    printf("per-dwell sigma vs read sigma: E[log2 sigma_dwell]=%.4f E[log2 sigma_read]=%.4f diff=%.4f bits\n",
        log_sig_dwell/nsig, log_sig_read/nsig, (log_sig_read - log_sig_dwell)/nsig);
    printf("MI(L_i; L_{i+1}) = %.4f bits\n", mi_u32(L1, L2, np, 6, 6));
    printf("MI(L_i; |jump_i|) = %.4f bits\n", mi_u32(L1, J1, np, 6, 8));
    printf("MI(|jump_i|; |jump_{i+1}|) = %.4f bits\n", mi_u32(J1, J2, np, 8, 8));
    printf("MI(level_i; sigma_i) = %.4f bits\n", mi_u32(LV, SG, np, 8, 8));
    printf("MI(L_i; level_i) = %.4f bits\n", mi_u32(L1, LV, np, 6, 8));
    printf("mean |jump| = %.2f\n", jump_abs_sum/njump);
    return 0;
}
