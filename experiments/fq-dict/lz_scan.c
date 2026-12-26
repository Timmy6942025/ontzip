#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#define HBITS 22
#define HSIZE (1u << HBITS)
#define MAX_CHAIN 64
#define MIN_MATCH 8

static inline uint64_t hash8(const uint8_t *p) {
    uint64_t x;
    memcpy(&x, p, 8);
    return (x * 0x9E3779B97F4A7C15ULL) >> (64 - HBITS);
}

static inline int match_len(const uint8_t *a, const uint8_t *b, int maxlen) {
    int l = 0;
    while (l + 8 <= maxlen) {
        uint64_t x, y;
        memcpy(&x, a + l, 8);
        memcpy(&y, b + l, 8);
        if (x != y) {
            uint64_t z = x ^ y;
            return l + (__builtin_ctzll(z) >> 3);
        }
        l += 8;
    }
    while (l < maxlen && a[l] == b[l]) l++;
    return l;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double*)a, y = *(const double*)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv) {
    int MIN_M = (argc > 1) ? atoi(argv[1]) : 8;
    size_t cap = 140000000;
    uint8_t *buf = malloc(cap);
    if (!buf) { fprintf(stderr, "oom buf\n"); return 1; }
    size_t N = 0;
    int n_reads = 0;
    int cap_reads = 10000;
    int64_t *offsets = malloc(cap_reads * sizeof(int64_t));
    int *lengths = malloc(cap_reads * sizeof(int));
    char *line = NULL;
    size_t linecap = 0;
    ssize_t len;
    int lineno = 0;
    while ((len = getline(&line, &linecap, stdin)) != -1) {
        if (lineno % 4 == 1) {
            while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r')) len--;
            if (N + (size_t)len > cap) {
                while (N + (size_t)len > cap) cap *= 2;
                buf = realloc(buf, cap);
                if (!buf) { fprintf(stderr, "oom realloc\n"); return 1; }
            }
            if (n_reads >= cap_reads) {
                cap_reads *= 2;
                offsets = realloc(offsets, cap_reads * sizeof(int64_t));
                lengths = realloc(lengths, cap_reads * sizeof(int));
            }
            offsets[n_reads] = (int64_t)N;
            lengths[n_reads] = (int)len;
            memcpy(buf + N, line, len);
            N += (size_t)len;
            n_reads++;
        }
        lineno++;
    }
    free(line);
    fprintf(stderr, "read %d reads, %zu bases\n", n_reads, N);

    uint16_t *rid = malloc(N * sizeof(uint16_t));
    for (int r = 0; r < n_reads; r++) {
        memset(rid + offsets[r], 0, 0);
        for (int j = 0; j < lengths[r]; j++) rid[offsets[r] + j] = (uint16_t)r;
    }
    int32_t *head = malloc(HSIZE * sizeof(int32_t));
    memset(head, 0xFF, HSIZE * sizeof(int32_t));
    int32_t *prev = malloc(N * sizeof(int32_t));
    if (!head || !prev || !rid) { fprintf(stderr, "oom tables\n"); return 1; }

    long long lit_count = 0, lit_bytes = 0;
    long long match_count = 0, match_bytes = 0;
    long long cross_count = 0, cross_bytes = 0;
    long long intra_count = 0, intra_bytes = 0;
    long long len_hist_cnt[9] = {0}, len_hist_bytes[9] = {0};
    long long cross_len_hist_cnt[9] = {0}, cross_len_hist_bytes[9] = {0};
    long long off_hist_cnt[32] = {0}, off_hist_bytes[32] = {0};
    double sum_log2_off = 0.0, sum_log2_len = 0.0, sum_2log2_len = 0.0;
    int max_match = 0;
    double bits_ideal = 0.0, bits_gamma = 0.0, bits_fixed = 0.0;
    const int NTHR = 10;
    int thr[10] = {16,24,32,48,64,128,256,512,1024,4096};
    long long long_cov[10] = {0}, long_cov_cross[10] = {0};
    long long long_cnt[10] = {0}, long_cnt_cross[10] = {0};
    long long *read_cross_long32 = calloc(n_reads, sizeof(long long));
    long long *read_cross_long64 = calloc(n_reads, sizeof(long long));
    long long *read_cross = calloc(n_reads, sizeof(long long));
    long long *read_intra = calloc(n_reads, sizeof(long long));
    long long *read_lit = calloc(n_reads, sizeof(long long));

    size_t i = 0;
    while (i < N) {
        int r = rid[i];
        size_t read_end = (size_t)offsets[r] + (size_t)lengths[r];
        int maxlen = (int)(read_end - i);
        if (maxlen > 65535) maxlen = 65535;
        int best_len = 0;
        size_t best_src = 0;
        if (maxlen >= MIN_M) {
            uint64_t h = hash8(buf + i);
            int32_t cand = head[h];
            int depth = 0;
            while (cand >= 0 && depth < MAX_CHAIN) {
                uint64_t x, y;
                memcpy(&x, buf + cand, 8);
                memcpy(&y, buf + i, 8);
                if (x == y) {
                    int l = 8 + match_len(buf + cand + 8, buf + i + 8, maxlen - 8);
                    if (l > best_len) {
                        best_len = l;
                        best_src = (size_t)cand;
                        if (l == maxlen) break;
                    }
                }
                cand = prev[cand];
                depth++;
            }
        }
        if (best_len >= MIN_M) {
            int sr = rid[best_src];
            int is_cross = (sr != r);
            long long off = (long long)(i - best_src);
            match_count++;
            match_bytes += best_len;
            if (is_cross) { cross_count++; cross_bytes += best_len; read_cross[r] += best_len; }
            else { intra_count++; intra_bytes += best_len; read_intra[r] += best_len; }
            if (best_len > max_match) max_match = best_len;
            int lb;
            if (best_len < 16) lb = 0;
            else if (best_len < 32) lb = 1;
            else if (best_len < 64) lb = 2;
            else if (best_len < 128) lb = 3;
            else if (best_len < 256) lb = 4;
            else if (best_len < 512) lb = 5;
            else if (best_len < 1024) lb = 6;
            else if (best_len < 4096) lb = 7;
            else lb = 8;
            len_hist_cnt[lb]++;
            len_hist_bytes[lb] += best_len;
            if (is_cross) { cross_len_hist_cnt[lb]++; cross_len_hist_bytes[lb] += best_len; }
            int ob = 0;
            long long t = off;
            while (t > 1) { t >>= 1; ob++; }
            if (ob > 31) ob = 31;
            off_hist_cnt[ob]++;
            off_hist_bytes[ob] += best_len;
            sum_log2_off += log2((double)off + 1.0);
            sum_log2_len += log2((double)best_len);
            sum_2log2_len += 2.0 * log2((double)best_len);
            {
                double c_ideal = log2((double)off + 1.0) + log2((double)best_len) + 2.0;
                double c_gamma = log2((double)off + 1.0) + 2.0 * log2((double)best_len) + 2.0;
                double c_fixed = 34.0;
                double lit_cost = 2.0 * (double)best_len;
                bits_ideal += (c_ideal < lit_cost) ? c_ideal : lit_cost;
                bits_gamma += (c_gamma < lit_cost) ? c_gamma : lit_cost;
                bits_fixed += (c_fixed < lit_cost) ? c_fixed : lit_cost;
            }
            for (int t = 0; t < NTHR; t++) {
                if (best_len >= thr[t]) {
                    long_cov[t] += best_len;
                    long_cnt[t]++;
                    if (is_cross) { long_cov_cross[t] += best_len; long_cnt_cross[t]++; }
                }
            }
            if (is_cross && best_len >= 32) read_cross_long32[r] += best_len;
            if (is_cross && best_len >= 64) read_cross_long64[r] += best_len;
            for (int p = (int)i; p < (int)i + best_len; p++) {
                if ((size_t)p + 8 <= N) {
                    uint64_t h = hash8(buf + p);
                    prev[p] = head[h];
                    head[h] = p;
                }
            }
            i += (size_t)best_len;
        } else {
            lit_count++;
            lit_bytes++;
            bits_ideal += 2.0; bits_gamma += 2.0; bits_fixed += 2.0;
            read_lit[r]++;
            if (i + 8 <= N) {
                uint64_t h = hash8(buf + i);
                prev[i] = head[h];
                head[h] = i;
            }
            i++;
        }
    }

    printf("total_bytes %zu\n", N);
    printf("n_reads %d\n", n_reads);
    printf("lit_count %lld\n", lit_count);
    printf("lit_bytes %lld\n", lit_bytes);
    printf("match_count %lld\n", match_count);
    printf("match_bytes %lld\n", match_bytes);
    printf("cross_count %lld\n", cross_count);
    printf("cross_bytes %lld\n", cross_bytes);
    printf("intra_count %lld\n", intra_count);
    printf("intra_bytes %lld\n", intra_bytes);
    printf("max_match %d\n", max_match);
    printf("sum_log2_off %.3f\n", sum_log2_off);
    printf("sum_log2_len %.3f\n", sum_log2_len);
    printf("sum_2log2_len %.3f\n", sum_2log2_len);
    const char *lb_names[9] = {"8-15","16-31","32-63","64-127","128-255","256-511","512-1023","1024-4095","4096+"};
    for (int b = 0; b < 9; b++) printf("len_hist %s %lld %lld %lld %lld\n", lb_names[b], len_hist_cnt[b], len_hist_bytes[b], cross_len_hist_cnt[b], cross_len_hist_bytes[b]);
    for (int b = 0; b < 32; b++) if (off_hist_cnt[b]) printf("off_hist %d %lld %lld\n", b, off_hist_cnt[b], off_hist_bytes[b]);
    printf("bits_ideal %.6f\n", bits_ideal / (double)N);
    printf("bits_gamma %.6f\n", bits_gamma / (double)N);
    printf("bits_fixed %.6f\n", bits_fixed / (double)N);
    for (int t = 0; t < NTHR; t++) {
        printf("long_thr %d %lld %lld %lld %lld\n", thr[t], long_cnt[t], long_cov[t], long_cnt_cross[t], long_cov_cross[t]);
    }
    // per-read coverage percentiles
    double *cc = malloc(n_reads * sizeof(double));
    double *ic = malloc(n_reads * sizeof(double));
    int nz_cross = 0, nz_intra = 0;
    for (int r = 0; r < n_reads; r++) {
        cc[r] = (double)read_cross[r] / (double)lengths[r];
        ic[r] = (double)read_intra[r] / (double)lengths[r];
        if (read_cross[r] > 0) nz_cross++;
        if (read_intra[r] > 0) nz_intra++;
    }
    qsort(cc, n_reads, sizeof(double), cmp_double);
    qsort(ic, n_reads, sizeof(double), cmp_double);
    printf("reads_with_cross %d\n", nz_cross);
    printf("reads_with_intra %d\n", nz_intra);
    int pcts[5] = {10, 50, 90, 99, 100};
    for (int k = 0; k < 5; k++) {
        int idx = (pcts[k] * n_reads) / 100;
        if (idx >= n_reads) idx = n_reads - 1;
        printf("cross_cov_p%d %.6f\n", pcts[k], cc[idx]);
        printf("intra_cov_p%d %.6f\n", pcts[k], ic[idx]);
    }
    double *cl32 = malloc(n_reads * sizeof(double));
    double *cl64 = malloc(n_reads * sizeof(double));
    for (int r = 0; r < n_reads; r++) {
        cl32[r] = (double)read_cross_long32[r] / (double)lengths[r];
        cl64[r] = (double)read_cross_long64[r] / (double)lengths[r];
    }
    qsort(cl32, n_reads, sizeof(double), cmp_double);
    qsort(cl64, n_reads, sizeof(double), cmp_double);
    for (int k = 0; k < 5; k++) {
        int idx = (pcts[k] * n_reads) / 100;
        if (idx >= n_reads) idx = n_reads - 1;
        printf("cross_long32_p%d %.6f\n", pcts[k], cl32[idx]);
        printf("cross_long64_p%d %.6f\n", pcts[k], cl64[idx]);
    }
    return 0;
}
