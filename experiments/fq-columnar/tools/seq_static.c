// Exact static order-k rANS size with 12-bit quantized tables (and 8-bit variant).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

static uint8_t *seqbuf = NULL;
static size_t seqlen = 0, seqcap = 0;
static uint32_t *offsets = NULL, *lens = NULL;
static int nreads = 0;

static void add_read(const char *s, size_t n) {
    if (seqlen + n + 1 > seqcap) {
        seqcap = seqcap ? seqcap * 2 : (1 << 20);
        while (seqcap < seqlen + n + 1) seqcap *= 2;
        seqbuf = realloc(seqbuf, seqcap);
    }
    if (nreads % 1024 == 0) {
        offsets = realloc(offsets, (nreads + 1024) * sizeof(uint32_t));
        lens = realloc(lens, (nreads + 1024) * sizeof(uint32_t));
    }
    offsets[nreads] = (uint32_t)seqlen;
    lens[nreads] = (uint32_t)n;
    memcpy(seqbuf + seqlen, s, n);
    seqlen += n;
    nreads++;
}
static inline int b2i(int c) { return c == 'A' ? 0 : c == 'C' ? 1 : c == 'G' ? 2 : 3; }

static void quantize12(const uint32_t *cnt, uint16_t *f) {
    uint64_t tot = (uint64_t)cnt[0] + cnt[1] + cnt[2] + cnt[3];
    if (tot == 0) { f[0] = f[1] = f[2] = f[3] = 1024; return; }
    int sum = 0, best = 0;
    for (int s = 0; s < 4; s++) {
        if (cnt[s] == 0) { f[s] = 0; continue; }
        uint64_t v = ((uint64_t)cnt[s] * 4096 + tot / 2) / tot;
        if (v < 1) v = 1;
        if (v > 4093) v = 4093;
        f[s] = (uint16_t)v;
        sum += (int)v;
        if (f[s] > f[best]) best = s;
    }
    int diff = 4096 - sum;
    f[best] = (uint16_t)((int)f[best] + diff);
}

static void quantize8(const uint32_t *cnt, uint8_t *f) {
    uint64_t tot = (uint64_t)cnt[0] + cnt[1] + cnt[2] + cnt[3];
    if (tot == 0) { f[0] = f[1] = f[2] = f[3] = 64; return; }
    int sum = 0, best = 0;
    for (int s = 0; s < 4; s++) {
        if (cnt[s] == 0) { f[s] = 0; continue; }
        uint64_t v = ((uint64_t)cnt[s] * 255 + tot / 2) / tot;
        if (v < 1) v = 1;
        if (v > 252) v = 252;
        f[s] = (uint8_t)v;
        sum += (int)v;
        if (f[s] > f[best]) best = s;
    }
    int diff = 255 - sum;
    f[best] = (uint8_t)((int)f[best] + diff);
}

int main(void) {
    size_t cap = 1 << 20;
    char *line = malloc(cap);
    ssize_t n;
    int rec = 0;
    while ((n = getline(&line, &cap, stdin)) > 0) {
        if (rec % 4 == 1) {
            while (n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) n--;
            add_read(line, (size_t)n);
        }
        rec++;
    }
    // max run length
    uint32_t maxrun = 0;
    for (int r = 0; r < nreads; r++) {
        const uint8_t *s = seqbuf + offsets[r];
        uint32_t len = lens[r], run = 1;
        for (uint32_t i = 1; i < len; i++) {
            if (s[i] == s[i-1]) { run++; if (run > maxrun) maxrun = run; } else run = 1;
        }
    }
    printf("max homopolymer run = %u\n", maxrun);
    for (int k = 4; k <= 9; k++) {
        size_t nctx = (size_t)1 << (2 * k);
        uint32_t *counts = calloc(nctx * 4, sizeof(uint32_t));
        uint32_t mask = (uint32_t)(nctx - 1);
        for (int r = 0; r < nreads; r++) {
            const uint8_t *s = seqbuf + offsets[r];
            uint32_t len = lens[r];
            uint32_t ctx = 0;
            for (uint32_t i = 0; i < len; i++) {
                int b = b2i(s[i]);
                counts[(size_t)ctx * 4 + b]++;
                ctx = ((ctx << 2) | (uint32_t)b) & mask;
            }
        }
        double bits12 = 0, bits8 = 0;
        for (size_t c = 0; c < nctx; c++) {
            uint32_t *cc = counts + c * 4;
            uint16_t f12[4]; uint8_t f8[4];
            quantize12(cc, f12);
            quantize8(cc, f8);
            for (int s = 0; s < 4; s++) {
                if (cc[s]) {
                    bits12 += (double)cc[s] * log2(4096.0 / f12[s]);
                    // expand 8-bit: f8*16, +16 to largest
                    int best = 0;
                    for (int j = 1; j < 4; j++) if (f8[j] > f8[best]) best = j;
                    int ff = f8[s] * 16 + (s == best ? 16 : 0);
                    bits8 += (double)cc[s] * log2(4096.0 / ff);
                }
            }
        }
        double t12 = 6.0 * nctx, t8 = 4.0 * nctx;
        printf("k=%d: 12bit data=%.0f B + table=%.0f B = %.0f B (%.5f bits/base) | 8bit data=%.0f B + table=%.0f B = %.0f B\n",
               k, bits12 / 8, t12, bits12 / 8 + t12, bits12 / seqlen, bits8 / 8, t8, bits8 / 8 + t8);
        free(counts);
    }
    return 0;
}
