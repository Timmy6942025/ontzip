// 2-state cheap predictor sweep for Signal H.
// Usage: eval7 <ontr> <chunk>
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

typedef struct { int32_t level, slope, prev_abs, prev_sign, age; } PState;
static inline void pinit(PState *p, int16_t x0) { p->level = x0; p->slope = 0; p->prev_abs = 16; p->prev_sign = 0; p->age = 100; }

// variants:
// 0 baseline int_T40
// 1 level+slope, reset slope on step, level += (ri>>1)+slope, slope += (ri>>3)-(slope>>3)
// 2 level+slope, reset slope, level += ri>>1, slope += (ri-slope)>>4
// 3 level+slope, reset slope, level += ri>>1, slope += (ri-slope)>>3
// 4 level+slope, reset slope, level += ri>>1, slope += ri>>4; slope -= slope>>4
// 5 level+slope, reset slope, level += ri>>1, slope += ri>>3; slope -= slope>>3
// 6 level+slope, reset slope, level += ri>>1, slope += ri>>4; slope -= slope>>3
// 7 level+slope, reset slope, level += (ri>>1)+slope, slope += ri>>4; slope -= slope>>4
// 8 level + (slope>>1), reset slope, level += ri>>1, slope += (ri-slope)>>3
// 9 baseline with two-level: |ri|>40 -> x; |ri|>20 -> level += (ri*3)>>2; else ri>>1
// 10 baseline T32
// 11 baseline T48
// 12 baseline with |ri|>40 -> x; else level += (ri>>1) + ((ri>>2) if |ri|>16 else 0)
// 13 level+slope, reset slope, level += ri>>1, slope += (ri-slope)>>5
// 14 level+slope, reset slope, level += (ri>>1)+slope, slope += (ri-slope)>>4
// 15 level+slope, reset slope, level += (ri>>1)+slope, slope += (ri-slope)>>3
static inline int32_t pred_val(const PState *p, int id) {
    switch (id) {
        case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 13: case 14: case 15:
            return p->level + p->slope;
        case 8: return p->level + (p->slope >> 1);
        default: return p->level;
    }
}
static inline void pupdate(PState *p, int id, int32_t x, int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    int32_t T = 40;
    if (id == 10) T = 32; else if (id == 11) T = 48;
    switch (id) {
        case 0: case 10: case 11:
            if (a > T) p->level = x; else p->level += ri >> 1;
            break;
        case 1:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += (ri >> 1) + p->slope; p->slope += (ri >> 3) - (p->slope >> 3); }
            break;
        case 2:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += ri >> 1; p->slope += (ri - p->slope) >> 4; }
            break;
        case 3:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += ri >> 1; p->slope += (ri - p->slope) >> 3; }
            break;
        case 4:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += ri >> 1; p->slope += ri >> 4; p->slope -= p->slope >> 4; }
            break;
        case 5:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += ri >> 1; p->slope += ri >> 3; p->slope -= p->slope >> 3; }
            break;
        case 6:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += ri >> 1; p->slope += ri >> 4; p->slope -= p->slope >> 3; }
            break;
        case 7:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += (ri >> 1) + p->slope; p->slope += ri >> 4; p->slope -= p->slope >> 4; }
            break;
        case 8:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += ri >> 1; p->slope += (ri - p->slope) >> 3; }
            break;
        case 9:
            if (a > 40) p->level = x;
            else if (a > 20) p->level += (ri * 3) >> 2;
            else p->level += ri >> 1;
            break;
        case 12:
            if (a > 40) p->level = x;
            else if (a > 16) p->level += (ri >> 1) + (ri >> 2);
            else p->level += ri >> 1;
            break;
        case 13:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += ri >> 1; p->slope += (ri - p->slope) >> 5; }
            break;
        case 14:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += (ri >> 1) + p->slope; p->slope += (ri - p->slope) >> 4; }
            break;
        case 15:
            if (a > T) { p->level = x; p->slope = 0; }
            else { p->level += (ri >> 1) + p->slope; p->slope += (ri - p->slope) >> 3; }
            break;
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
    if (argc < 3) { fprintf(stderr, "usage: eval7 <ontr> <chunk>\n"); return 1; }
    load(argv[1]);
    uint64_t chunk = strtoull(argv[2], 0, 10);
    const char *names[] = {"base_T40","lvl+slp_1","lvl+slp_2","lvl+slp_3","lvl+slp_4","lvl+slp_5","lvl+slp_6","lvl+slp_7","lvl+slp/2","2lvl","base_T32","base_T48","2lvl_b","lvl+slp_13","lvl+slp_14","lvl+slp_15"};
    for (int id = 0; id < 16; id++) {
        uint64_t *hist[2];
        int nctx[2] = {4, 8};
        for (int m = 0; m < 2; m++) hist[m] = calloc((size_t)nctx[m] * NB, sizeof(uint64_t));
        uint64_t cnt[2][8]; memset(cnt, 0, sizeof(cnt));
        uint64_t rice1 = 0, hdr = 0;
        uint32_t *ch = malloc(NB * 4);
        for (uint64_t r = 0; r < n_reads; r++) {
            const int16_t *s = reads[r].s; uint32_t n = reads[r].n;
            uint32_t start = 0;
            while (start < n) {
                uint32_t end = start + (uint32_t)chunk; if (end > n) end = n;
                if (end - start <= 1) { start = end; continue; }
                PState p; pinit(&p, s[start]);
                memset(ch, 0, NB * 4);
                int mb = 0;
                for (uint32_t i = start + 1; i < end; i++) {
                    int32_t x = s[i];
                    int32_t pred = pred_val(&p, id);
                    int32_t ri = x - pred;
                    int pa = p.prev_abs;
                    int b4 = pa < 8 ? 0 : (pa < 16 ? 1 : (pa < 32 ? 2 : 3));
                    int sgn = p.prev_sign < 0 ? 1 : 0;
                    int c0 = b4, c1 = b4 * 2 + sgn;
                    pupdate(&p, id, x, ri);
                    uint32_t u = zigzag(ri);
                    if (u >= NB) u = NB - 1;
                    if ((int)u > mb) mb = (int)u;
                    ch[u]++;
                    hist[0][(size_t)c0 * NB + u]++; cnt[0][c0]++;
                    hist[1][(size_t)c1 * NB + u]++; cnt[1][c1]++;
                }
                int bk; rice1 += rice_bits_chunk(ch, mb, &bk);
                hdr += 24; start = end;
            }
        }
        double total = (double)total_samples;
        double h[2];
        for (int m = 0; m < 2; m++) { h[m] = 0; for (int c = 0; c < nctx[m]; c++) h[m] += h0_bits(hist[m] + (size_t)c * NB, cnt[m][c], NB); h[m] /= total; }
        printf("%-12s rice1=%.4f  H4=%.4f H4xS=%.4f\n", names[id], (double)(rice1 + hdr) / total, h[0], h[1]);
        for (int m = 0; m < 2; m++) free(hist[m]);
        free(ch);
    }
    return 0;
}
