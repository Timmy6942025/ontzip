#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#define HBITS 22
#define HSIZE (1u << HBITS)
#define MAX_CHAIN 48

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

static inline uint8_t comp_base(uint8_t c) {
    switch (c) {
        case 'A': return 'T';
        case 'C': return 'G';
        case 'G': return 'C';
        case 'T': return 'A';
        default: return c;
    }
}

int main(int argc, char **argv) {
    int MIN_M = (argc > 1) ? atoi(argv[1]) : 16;
    long long block_size = (argc > 2) ? atoll(argv[2]) : 0;
    int use_rc = (argc > 3) ? atoi(argv[3]) : 1;
    size_t cap = 140000000;
    uint8_t *fwd = malloc(cap);
    if (!fwd) { fprintf(stderr, "oom fwd\n"); return 1; }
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
                fwd = realloc(fwd, cap);
                if (!fwd) { fprintf(stderr, "oom realloc\n"); return 1; }
            }
            if (n_reads >= cap_reads) {
                cap_reads *= 2;
                offsets = realloc(offsets, cap_reads * sizeof(int64_t));
                lengths = realloc(lengths, cap_reads * sizeof(int));
            }
            offsets[n_reads] = (int64_t)N;
            lengths[n_reads] = (int)len;
            memcpy(fwd + N, line, len);
            N += (size_t)len;
            n_reads++;
        }
        lineno++;
    }
    free(line);
    fprintf(stderr, "read %d reads, %zu bases, rc=%d block=%lld min=%d\n", n_reads, N, use_rc, block_size, MIN_M);

    int n_seg = use_rc ? 2 * n_reads : n_reads;
    size_t B = use_rc ? 2 * N : N;
    uint8_t *buf = malloc(B + 8);
    memset(buf + B, 0, 8);
    int64_t *seg_start = malloc(n_seg * sizeof(int64_t));
    int64_t *seg_end = malloc(n_seg * sizeof(int64_t));
    uint16_t *seg_idx = malloc(B * sizeof(uint16_t));
    if (!buf || !seg_start || !seg_end || !seg_idx) { fprintf(stderr, "oom seg\n"); return 1; }
    size_t cur = 0;
    for (int r = 0; r < n_reads; r++) {
        int l = lengths[r];
        int s = use_rc ? 2 * r : r;
        seg_start[s] = (int64_t)cur;
        seg_end[s] = (int64_t)(cur + l);
        memcpy(buf + cur, fwd + offsets[r], l);
        for (int j = 0; j < l; j++) seg_idx[cur + j] = (uint16_t)s;
        cur += l;
        if (use_rc) {
            int sr = 2 * r + 1;
            seg_start[sr] = (int64_t)cur;
            seg_end[sr] = (int64_t)(cur + l);
            for (int j = 0; j < l; j++) buf[cur + j] = comp_base(fwd[offsets[r] + l - 1 - j]);
            for (int j = 0; j < l; j++) seg_idx[cur + j] = (uint16_t)sr;
            cur += l;
        }
    }
    free(fwd);
    int32_t *head = malloc(HSIZE * sizeof(int32_t));
    memset(head, 0xFF, HSIZE * sizeof(int32_t));
    int32_t *prev = malloc(B * sizeof(int32_t));
    if (!head || !prev) { fprintf(stderr, "oom tables\n"); return 1; }

    long long lit_count = 0, lit_bytes = 0;
    long long match_count = 0, match_bytes = 0;
    long long cross_count = 0, cross_bytes = 0;
    long long cross_rc_count = 0, cross_rc_bytes = 0;
    long long cross_fwd_count = 0, cross_fwd_bytes = 0;
    long long intra_count = 0, intra_bytes = 0;
    long long len_hist_cnt[9] = {0}, len_hist_bytes[9] = {0};
    long long cross_len_cnt[9] = {0}, cross_len_bytes[9] = {0};
    long long rc_len_cnt[9] = {0}, rc_len_bytes[9] = {0};
    double bits_ideal = 0.0, bits_gamma = 0.0, bits_fixed = 0.0;
    const int NTHR = 9;
    int thr[9] = {16,24,32,48,64,128,256,512,1024};
    long long long_cnt[9] = {0}, long_cov[9] = {0};
    long long long_cross_cnt[9] = {0}, long_cross_cov[9] = {0};
    long long long_rc_cnt[9] = {0}, long_rc_cov[9] = {0};
    int max_match = 0;
    long long cur_block = -1;

    for (int r = 0; r < n_reads; r++) {
        int l = lengths[r];
        int s = use_rc ? 2 * r : r;
        size_t tstart = (size_t)seg_start[s];
        if (block_size > 0) {
            long long blk = offsets[r] / block_size;
            if (blk != cur_block) {
                memset(head, 0xFF, HSIZE * sizeof(int32_t));
                cur_block = blk;
            }
        }
        int i = 0;
        while (i < l) {
            size_t pos = tstart + (size_t)i;
            int maxlen = l - i;
            if (maxlen > 65535) maxlen = 65535;
            int best_len = 0;
            size_t best_src = 0;
            if (maxlen >= MIN_M) {
                uint64_t h = hash8(buf + pos);
                int32_t cand = head[h];
                int depth = 0;
                while (cand >= 0 && depth < MAX_CHAIN) {
                    int64_t src_end = seg_end[seg_idx[cand]];
                    int64_t avail = src_end - (int64_t)cand;
                    int limit = maxlen;
                    if (avail < (int64_t)limit) limit = (int)avail;
                    if (limit >= MIN_M) {
                        uint64_t x, y;
                        memcpy(&x, buf + cand, 8);
                        memcpy(&y, buf + pos, 8);
                        if (x == y) {
                            int ml = 8 + match_len(buf + cand + 8, buf + pos + 8, limit - 8);
                            if (ml > best_len) {
                                best_len = ml;
                                best_src = (size_t)cand;
                                if (ml == maxlen) break;
                            }
                        }
                    }
                    cand = prev[cand];
                    depth++;
                }
            }
            if (best_len >= MIN_M) {
                int src_seg = seg_idx[best_src];
                int src_read = use_rc ? (src_seg / 2) : src_seg;
                int src_strand = use_rc ? (src_seg % 2) : 0;
                int is_cross = (src_read != r);
                long long off_ref = (long long)(best_src - (size_t)seg_start[src_seg]);
                match_count++;
                match_bytes += best_len;
                if (is_cross) {
                    cross_count++; cross_bytes += best_len;
                    if (src_strand == 1) { cross_rc_count++; cross_rc_bytes += best_len; }
                    else { cross_fwd_count++; cross_fwd_bytes += best_len; }
                } else { intra_count++; intra_bytes += best_len; }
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
                len_hist_cnt[lb]++; len_hist_bytes[lb] += best_len;
                if (is_cross) { cross_len_cnt[lb]++; cross_len_bytes[lb] += best_len; }
                if (is_cross && src_strand == 1) { rc_len_cnt[lb]++; rc_len_bytes[lb] += best_len; }
                double c_ideal = log2((double)off_ref + 1.0) + log2((double)src_read + 1.0) + 1.0 + log2((double)best_len) + 2.0;
                double c_gamma = log2((double)off_ref + 1.0) + log2((double)src_read + 1.0) + 1.0 + 2.0 * log2((double)best_len) + 2.0;
                double c_fixed = 47.0;
                double lit_cost = 2.0 * (double)best_len;
                bits_ideal += (c_ideal < lit_cost) ? c_ideal : lit_cost;
                bits_gamma += (c_gamma < lit_cost) ? c_gamma : lit_cost;
                bits_fixed += (c_fixed < lit_cost) ? c_fixed : lit_cost;
                for (int t = 0; t < NTHR; t++) {
                    if (best_len >= thr[t]) {
                        long_cov[t] += best_len; long_cnt[t]++;
                        if (is_cross) { long_cross_cov[t] += best_len; long_cross_cnt[t]++; }
                        if (is_cross && src_strand == 1) { long_rc_cov[t] += best_len; long_rc_cnt[t]++; }
                    }
                }
                for (int p = i; p < i + best_len; p++) {
                    size_t pp = tstart + (size_t)p;
                    if (pp + 8 <= B) {
                        uint64_t h = hash8(buf + pp);
                        prev[pp] = head[h];
                        head[h] = (int32_t)pp;
                    }
                }
                i += best_len;
            } else {
                lit_count++; lit_bytes++;
                bits_ideal += 2.0; bits_gamma += 2.0; bits_fixed += 2.0;
                if (pos + 8 <= B) {
                    uint64_t h = hash8(buf + pos);
                    prev[pos] = head[h];
                    head[h] = (int32_t)pos;
                }
                i++;
            }
        }
        if (use_rc) {
            int sr = 2 * r + 1;
            size_t rstart = (size_t)seg_start[sr];
            for (int p = 0; p < l; p++) {
                size_t pp = rstart + (size_t)p;
                if (pp + 8 <= B) {
                    uint64_t h = hash8(buf + pp);
                    prev[pp] = head[h];
                    head[h] = (int32_t)pp;
                }
            }
        }
    }

    printf("total_bytes %zu\n", N);
    printf("n_reads %d\n", n_reads);
    printf("min_match %d\n", MIN_M);
    printf("block_size %lld\n", block_size);
    printf("use_rc %d\n", use_rc);
    printf("lit_count %lld\n", lit_count);
    printf("lit_bytes %lld\n", lit_bytes);
    printf("match_count %lld\n", match_count);
    printf("match_bytes %lld\n", match_bytes);
    printf("cross_count %lld\n", cross_count);
    printf("cross_bytes %lld\n", cross_bytes);
    printf("cross_rc_count %lld\n", cross_rc_count);
    printf("cross_rc_bytes %lld\n", cross_rc_bytes);
    printf("cross_fwd_count %lld\n", cross_fwd_count);
    printf("cross_fwd_bytes %lld\n", cross_fwd_bytes);
    printf("intra_count %lld\n", intra_count);
    printf("intra_bytes %lld\n", intra_bytes);
    printf("max_match %d\n", max_match);
    printf("bits_ideal %.6f\n", bits_ideal / (double)N);
    printf("bits_gamma %.6f\n", bits_gamma / (double)N);
    printf("bits_fixed %.6f\n", bits_fixed / (double)N);
    const char *lb_names[9] = {"8-15","16-31","32-63","64-127","128-255","256-511","512-1023","1024-4095","4096+"};
    for (int b = 0; b < 9; b++) printf("len_hist %s %lld %lld %lld %lld %lld %lld\n", lb_names[b], len_hist_cnt[b], len_hist_bytes[b], cross_len_cnt[b], cross_len_bytes[b], rc_len_cnt[b], rc_len_bytes[b]);
    for (int t = 0; t < NTHR; t++) printf("long_thr %d %lld %lld %lld %lld %lld %lld\n", thr[t], long_cnt[t], long_cov[t], long_cross_cnt[t], long_cross_cov[t], long_rc_cnt[t], long_rc_cov[t]);
    return 0;
}
