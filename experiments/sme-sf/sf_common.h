#ifndef SIG_FLOOR_COMMON_H
#define SIG_FLOOR_COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef struct {
    uint64_t n_reads;
    int16_t **sigs;
    uint32_t *lens;
    uint8_t *buf;
    size_t total;
    uint16_t *channels;
    uint8_t *wells;
    int32_t *read_numbers;
    int64_t *start_samples;
    float *offsets, *scales, *med_before;
    int meta_contig;
} Corpus;

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}

static Corpus load_corpus(const char *path) {
    size_t len; uint8_t *buf = read_file(path, &len);
    if (memcmp(buf, "ONTR", 4) != 0) { fprintf(stderr, "bad magic\n"); exit(1); }
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    Corpus c; memset(&c, 0, sizeof(c));
    c.n_reads = n_reads; c.buf = buf;
    c.sigs = malloc(sizeof(void*) * n_reads);
    c.lens = malloc(sizeof(uint32_t) * n_reads);
    c.channels = malloc(sizeof(uint16_t) * n_reads);
    c.wells = malloc(sizeof(uint8_t) * n_reads);
    c.read_numbers = malloc(sizeof(int32_t) * n_reads);
    c.start_samples = malloc(sizeof(int64_t) * n_reads);
    c.offsets = malloc(sizeof(float) * n_reads);
    c.scales = malloc(sizeof(float) * n_reads);
    c.med_before = malloc(sizeof(float) * n_reads);
    size_t pos = 16, total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16;
        memcpy(&c.channels[r], buf + pos, 2); pos += 2;
        c.wells[r] = buf[pos]; pos += 1;
        pos += 3; // pore_type, end_reason, forced
        memcpy(&c.read_numbers[r], buf + pos, 4); pos += 4;
        memcpy(&c.start_samples[r], buf + pos, 8); pos += 8;
        memcpy(&c.offsets[r], buf + pos, 4); pos += 4;
        memcpy(&c.scales[r], buf + pos, 4); pos += 4;
        memcpy(&c.med_before[r], buf + pos, 4); pos += 4;
        pos += 4; // reserved
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        c.sigs[r] = (int16_t *)(buf + pos); c.lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    c.total = total;
    return c;
}

static double entropy_i32_range(const int32_t *v, size_t n, int lo, int hi) {
    int m = hi - lo + 1;
    uint32_t *cnt = calloc(m, sizeof(uint32_t));
    size_t out = 0;
    for (size_t i = 0; i < n; i++) { int x = v[i]; if (x < lo || x > hi) continue; cnt[x - lo]++; out++; }
    double h = 0;
    for (int i = 0; i < m; i++) if (cnt[i]) { double p = (double)cnt[i] / out; h -= p * log2(p); }
    free(cnt);
    return h;
}

static double cond_entropy_i32(const int32_t *v, const int32_t *ctx, size_t n, int nctx, int lo, int hi) {
    int m = hi - lo + 1;
    uint32_t *cnt = calloc((size_t)nctx * m, sizeof(uint32_t));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int x = v[i]; if (x < lo || x > hi) continue;
        cnt[(size_t)c * m + (x - lo)]++; tot[c]++;
    }
    double h = 0; size_t N = 0;
    for (int c = 0; c < nctx; c++) {
        if (!tot[c]) continue;
        double hc = 0;
        for (int i = 0; i < m; i++) if (cnt[(size_t)c * m + i]) { double p = (double)cnt[(size_t)c * m + i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c]; N += tot[c];
    }
    free(cnt); free(tot);
    return N ? h / N : 0.0;
}

static double entropy_u32(const uint32_t *v, size_t n, uint32_t maxv) {
    uint32_t *cnt = calloc(maxv, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) { uint32_t x = v[i]; if (x >= maxv) x = maxv - 1; cnt[x]++; }
    double h = 0;
    for (uint32_t i = 0; i < maxv; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    free(cnt);
    return h;
}
#endif
