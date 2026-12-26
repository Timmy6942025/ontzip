// Predictor variant sweep for Signal H (H4/H8/H4xS/H4xSxA + Rice1/Rice4).
// Usage: eval4 <ontr> <chunk>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef struct { const int16_t *s; uint32_t n; } Read;
static Read *reads;
static uint64_t n_reads, total_samples;
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void load(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(sz); if (fread(buf, 1, sz, f) != (size_t)sz) exit(1); fclose(f);
    n_reads = *(uint64_t *)(buf + 8); reads = calloc(n_reads, sizeof(Read));
    uint64_t pos = 16;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint32_t n = rd32(buf + pos + 50);
        reads[r].s = (const int16_t *)(buf + pos + 54); reads[r].n = n; total_samples += n;
        pos += 54 + (uint64_t)n * 2;
    }
}
static inline uint32_t zigzag(int32_t r) { return r >= 0 ? (uint32_t)(r << 1) : (uint32_t)((-r << 1) - 1); }

typedef struct { int32_t level, prev_abs, prev_sign, age; } PState;
static inline void pinit(PState *p, int16_t x0) { p->level = (int32_t)x0 << 8; p->prev_abs = 16; p->prev_sign = 0; p->age = 100; }

// variants:
// 0: Q8 ewma128 T40 (baseline)
// 1: Q8 ewma128 T32
// 2: Q8 ewma128 T48
// 3: int ewma128 T40 (level in sample units)
// 4: int ewma128 T32
// 5: int ewma128 T48
// 6: int ewma192 T40 (r - r>>2)
// 7: int ewma160 T40 (r>>1 + r>>3)
// 8: Q8 ewma128 T40 two-level (a>128 -> x<<8; a>40 -> r-r>>2; else r>>1)
// 9: Q8 ewma128 T40 with age tracked (reset age on step)
// 10: int ewma128 T40 with age tracked
// 11: Q8 ewma128 T40 with sign tracked (prev_sign = sign of ri)
// 12: Q8 ewma128 T40, reset to x<<8, else level += (r*3)>>3
// 13: Q8 ewma128 T40, reset to x<<8, else level += (r*5)>>3
// 14: Q8 ewma128 T40, reset to x<<8, else level += (r*3)>>2
// 15: int ewma128 T40, reset to x, else level += r>>1, with prev_abs updated from ri
static inline int32_t pred_val(const PState *p, int id) {
    if (id >= 3 && id <= 7) return p->level;
    if (id == 10) return p->level;
    if (id == 15) return p->level;
    return (p->level + 128) >> 8;
}
static inline void pupdate(PState *p, int id, int32_t x, int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    int32_t T = 40;
    if (id == 1 || id == 4) T = 32; else if (id == 2 || id == 5) T = 48;
    if (id >= 3 && id <= 7) {
        int32_t r = x - p->level;
        if (a > T) p->level = x;
        else if (id == 6) p->level += r - (r >> 2);
        else if (id == 7) p->level += (r >> 1) + (r >> 3);
        else p->level += r >> 1;
    } else if (id == 10) {
        int32_t r = x - p->level;
        if (a > T) { p->level = x; p->age = 0; } else { p->level += r >> 1; if (p->age < 65535) p->age++; }
    } else if (id == 15) {
        int32_t r = x - p->level;
        if (a > T) p->level = x; else p->level += r >> 1;
    } else {
        int32_t r = (x << 8) - p->level;
        if (id == 8) {
            if (a > 128) p->level = x << 8;
            else if (a > 40) p->level += r - (r >> 2);
            else p->level += r >> 1;
        } else if (a > T) {
            p->level = x << 8;
            if (id == 9) p->age = 0;
        } else {
            if (id == 12) p->level += (r * 3) >> 3;
            else if (id == 13) p->level += (r * 5) >> 3;
            else if (id == 14) p->level += (r * 3) >> 2;
            else p->level += r >> 1;
            if (id == 9 && p->age < 65535) p->age++;
        }
    }
    p->prev_abs = a;
    p->prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
}

#define NB 16384
static uint64_t rice_bits_chunk(const uint32_t *hist, int maxbin, int *best_k) {
    uint64_t best = ~0ULL; int bk = 0;
    for (int k = 0; k <= 16; k++) {
        uint64_t bits = 0;
        for (int u = 0; u <= maxbin; u++) {
            uint32_t c = hist[u]; if (!c) continue;
            uint32_t q = (uint32_t)u >> k;
            if (q >= 32) bits += (uint64_t)c * 50; else bits += (uint64_t)c * (q + 1 + k);
        }
        if (bits < best) { best = bits; bk = k; }
    }
    *best_k = bk; return best;
}
static double h0_bits(const uint64_t *hist, uint64_t count, int nbins) {
    double h = 0;
    for (int i = 0; i < nbins; i++) if (hist[i]) { double p = (double)hist[i] / (double)count; h -= p * log2(p); }
    return h * (double)count;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: eval4 <ontr> <chunk>\n"); return 1; }
    load(argv[1]);
    uint64_t chunk = strtoull(argv[2], 0, 10);
    const char *names[] = {"Q8_T40","Q8_T32","Q8_T48","int_T40","int_T32","int_T48","int192_T40","int160_T40","Q8_2lvl","Q8_T40_age","int_T40_age","Q8_T40_sign","Q8_3_8","Q8_5_8","Q8_3_4","int_T40b"};
    int nvar = 16;
    for (int id = 0; id < nvar; id++) {
        // contexts: 0=H4, 1=H4xS, 2=H4xSxA, 3=H8xS
        uint64_t *hist[4];
        int nctx[4] = {4, 8, 16, 16};
        for (int m = 0; m < 4; m++) hist[m] = calloc((size_t)nctx[m] * NB, sizeof(uint64_t));
        uint64_t cnt[4][16]; memset(cnt, 0, sizeof(cnt));
        uint64_t rice1 = 0, rice4 = 0, hdr = 0, coded = 0;
        uint32_t *ch = malloc(NB * 4), *ch4 = malloc(4 * NB * 4);
        for (uint64_t r = 0; r < n_reads; r++) {
            const int16_t *s = reads[r].s; uint32_t n = reads[r].n;
            uint32_t start = 0;
            while (start < n) {
                uint32_t end = start + (uint32_t)chunk; if (end > n) end = n;
                if (end - start <= 1) { start = end; continue; }
                PState p; pinit(&p, s[start]);
                memset(ch, 0, NB * 4); memset(ch4, 0, 4 * NB * 4);
                int mb = 0, mb4[4] = {0,0,0,0};
                for (uint32_t i = start + 1; i < end; i++) {
                    int32_t x = s[i];
                    int32_t pred = pred_val(&p, id);
                    int32_t ri = x - pred;
                    int pa = p.prev_abs;
                    int b4 = pa < 8 ? 0 : (pa < 16 ? 1 : (pa < 32 ? 2 : 3));
                    int b8 = pa < 4 ? 0 : (pa < 8 ? 1 : (pa < 12 ? 2 : (pa < 16 ? 3 : (pa < 24 ? 4 : (pa < 32 ? 5 : (pa < 48 ? 6 : 7))))));
                    int sgn = p.prev_sign < 0 ? 1 : 0;
                    int age2 = p.age < 2 ? 0 : 1;
                    int c[4] = { b4, b4 * 2 + sgn, b4 * 4 + sgn * 2 + age2, b8 * 2 + sgn };
                    pupdate(&p, id, x, ri);
                    uint32_t u = zigzag(ri);
                    if (u >= NB) u = NB - 1;
                    if ((int)u > mb) mb = (int)u;
                    ch[u]++;
                    ch4[b4 * NB + u]++; if ((int)u > mb4[b4]) mb4[b4] = (int)u;
                    for (int m = 0; m < 4; m++) { hist[m][(size_t)c[m] * NB + u]++; cnt[m][c[m]]++; }
                    coded++;
                }
                int bk; rice1 += rice_bits_chunk(ch, mb, &bk);
                for (int b = 0; b < 4; b++) { int bk2; rice4 += rice_bits_chunk(ch4 + b * NB, mb4[b], &bk2); }
                hdr += 24; start = end;
            }
        }
        double total = (double)total_samples;
        double h[4];
        for (int m = 0; m < 4; m++) { h[m] = 0; for (int c = 0; c < nctx[m]; c++) h[m] += h0_bits(hist[m] + (size_t)c * NB, cnt[m][c], NB); h[m] /= total; }
        printf("%-12s rice1=%.4f rice4=%.4f  H4=%.4f H4xS=%.4f H4xSxA=%.4f H8xS=%.4f\n",
               names[id], (double)(rice1 + hdr) / total, (double)(rice4 + hdr * 4) / total, h[0], h[1], h[2], h[3]);
        for (int m = 0; m < 4; m++) free(hist[m]);
        free(ch); free(ch4);
    }
    return 0;
}
