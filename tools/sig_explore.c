// Fast signal predictor exploration on ONTR v1 corpus.
// Build: clang -O3 -o tools/sig_explore tools/sig_explore.c
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}

static double entropy_bits(const int32_t *v, size_t n, int32_t lo, int32_t hi) {
    size_t range = (size_t)(hi - lo + 1);
    uint32_t *cnt = calloc(range, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) { int32_t x = v[i]; if (x < lo) x = lo; if (x > hi) x = hi; cnt[x - lo]++; }
    double h = 0;
    for (size_t i = 0; i < range; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    free(cnt); return h;
}

static inline int32_t zz(int32_t x) { return x >= 0 ? x * 2 : -x * 2 - 1; }

// Predictor variants; fill res[] with residuals, return number of steps.
static size_t pred_ewma(const int16_t *s, size_t n, int32_t *res, int thresh, int alpha_num, int alpha_den) {
    int32_t level = s[0]; size_t steps = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t x = s[i]; int32_t r = x - level; res[i] = r;
        if (r > thresh || r < -thresh) { steps++; level = x; }
        else { level += (r * alpha_num) / alpha_den; }
    }
    return steps;
}

// Hold level until K consecutive samples outside threshold, then jump to their mean.
static size_t pred_confirm(const int16_t *s, size_t n, int32_t *res, int thresh, int k) {
    int32_t level = s[0]; size_t steps = 0; int out = 0; int64_t sum = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t x = s[i]; int32_t r = x - level; res[i] = r;
        if (r > thresh || r < -thresh) {
            out++; sum += x;
            if (out >= k) { steps++; level = (int32_t)(sum / out); out = 0; sum = 0; }
        } else { out = 0; sum = 0; }
    }
    return steps;
}

// Running-mean dwell predictor: reset on |r|>thresh; level = mean of dwell so far.
static size_t pred_mean(const int16_t *s, size_t n, int32_t *res, int thresh) {
    int32_t level = s[0]; size_t steps = 0; int64_t sum = s[0]; int32_t cnt = 1;
    for (size_t i = 0; i < n; i++) {
        int32_t x = s[i]; int32_t r = x - level; res[i] = r;
        if (r > thresh || r < -thresh) { steps++; level = x; sum = x; cnt = 1; }
        else { sum += x; cnt++; level = (int32_t)((sum + (sum >= 0 ? cnt/2 : -cnt/2)) / cnt); }
    }
    return steps;
}

// Median of last W samples (W=5 or 9), computed with insertion sort on small window.
static size_t pred_median(const int16_t *s, size_t n, int32_t *res, int w) {
    int32_t win[32]; int32_t level = s[0];
    for (int i = 0; i < w; i++) win[i] = s[0];
    size_t steps = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t x = s[i]; int32_t r = x - level; res[i] = r;
        if (r > 24 || r < -24) steps++;
        // shift window
        for (int j = w - 1; j > 0; j--) win[j] = win[j-1];
        win[0] = x;
        int32_t tmp[32]; memcpy(tmp, win, sizeof(int32_t) * w);
        for (int a = 1; a < w; a++) { int32_t v = tmp[a]; int b = a - 1; while (b >= 0 && tmp[b] > v) { tmp[b+1] = tmp[b]; b--; } tmp[b+1] = v; }
        level = tmp[w/2];
    }
    return steps;
}

// Two-threshold hysteresis: if |r|>hi jump; if |r|>lo, nudge level toward x by 1/8.
static size_t pred_hyst(const int16_t *s, size_t n, int32_t *res, int lo, int hi) {
    int32_t level = s[0]; size_t steps = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t x = s[i]; int32_t r = x - level; res[i] = r;
        if (r > hi || r < -hi) { steps++; level = x; }
        else if (r > lo || r < -lo) { level += r / 8; }
    }
    return steps;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    if (memcmp(buf, "ONTR", 4) != 0) { fprintf(stderr, "bad magic\n"); return 1; }
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    // collect reads
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16; // read_id
        pos += 2 + 1 + 1 + 1 + 1 + 4 + 8 + 16; // metadata 34 bytes
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    printf("reads=%llu samples=%zu raw_bytes=%zu\n", (unsigned long long)n_reads, total, total * 2);
    int32_t *res = malloc(sizeof(int32_t) * (total + 16));
    // delta baseline
    size_t k = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        for (uint32_t i = 0; i < n; i++) res[k++] = i == 0 ? s[i] : (int32_t)s[i] - (int32_t)s[i-1];
    }
    printf("delta zigzag H0: %.3f bits/sample\n", entropy_bits(res, total, -32768, 32767));
    // zigzag entropy
    for (size_t i = 0; i < total; i++) res[i] = zz(res[i]);
    printf("delta zigzag(zz) H0: %.3f bits/sample\n", entropy_bits(res, total, 0, 65535));

    struct { const char *name; int kind; int a; int b; } tests[] = {
        {"ewma t=12 a=1/8", 0, 12, 8}, {"ewma t=20 a=1/8", 0, 20, 8}, {"ewma t=30 a=1/8", 0, 30, 8},
        {"ewma t=40 a=1/8", 0, 40, 8}, {"ewma t=30 a=1/16", 0, 30, 16}, {"ewma t=40 a=1/16", 0, 40, 16},
        {"ewma t=50 a=1/16", 0, 50, 16}, {"ewma t=60 a=1/16", 0, 60, 16},
        {"confirm t=20 k=2", 1, 20, 2}, {"confirm t=25 k=2", 1, 25, 2}, {"confirm t=30 k=2", 1, 30, 2},
        {"confirm t=30 k=3", 1, 30, 3}, {"confirm t=40 k=2", 1, 40, 2},
        {"mean t=20", 2, 20, 0}, {"mean t=30", 2, 30, 0}, {"mean t=40", 2, 40, 0}, {"mean t=50", 2, 50, 0},
        {"median w=5", 3, 5, 0}, {"median w=9", 3, 9, 0}, {"median w=15", 3, 15, 0},
        {"hyst lo=8 hi=30", 4, 8, 30}, {"hyst lo=12 hi=40", 4, 12, 40}, {"hyst lo=16 hi=50", 4, 16, 50},
    };
    int nt = sizeof(tests) / sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        size_t steps = 0; k = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            switch (tests[t].kind) {
                case 0: steps += pred_ewma(s, n, res + k, tests[t].a, 1, tests[t].b); break;
                case 1: steps += pred_confirm(s, n, res + k, tests[t].a, tests[t].b); break;
                case 2: steps += pred_mean(s, n, res + k, tests[t].a); break;
                case 3: steps += pred_median(s, n, res + k, tests[t].a); break;
                case 4: steps += pred_hyst(s, n, res + k, tests[t].a, tests[t].b); break;
            }
            k += n;
        }
        double h = entropy_bits(res, total, -32768, 32767);
        printf("%-22s H0=%.3f bits/sample  steps=%.4f/sample\n", tests[t].name, h, (double)steps / total);
    }
    return 0;
}
