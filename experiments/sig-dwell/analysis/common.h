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
    Corpus c; c.n_reads = n_reads; c.buf = buf;
    c.sigs = malloc(sizeof(void*) * n_reads);
    c.lens = malloc(sizeof(uint32_t) * n_reads);
    size_t pos = 16, total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16 + 34;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        c.sigs[r] = (int16_t *)(buf + pos); c.lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    c.total = total;
    return c;
}

static double entropy_i32(const int32_t *v, size_t n) {
    static uint32_t cnt[65536];
    memset(cnt, 0, sizeof(cnt));
    for (size_t i = 0; i < n; i++) { int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= 65536) x = 65535; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    return h;
}

#define MAXCTX 1024
static double cond_entropy_i32(const int32_t *v, const int32_t *ctx, size_t n, int nctx) {
    static uint32_t cnt[MAXCTX][65536]; static uint32_t tot[MAXCTX];
    if (nctx > MAXCTX) nctx = MAXCTX;
    memset(cnt, 0, sizeof(cnt)); memset(tot, 0, sizeof(tot));
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= 65536) x = 65535;
        cnt[c][x]++; tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < 65536; i++) if (cnt[c][i]) { double p = (double)cnt[c][i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    return h / n;
}
