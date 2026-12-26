// Context + Rice/rANS cost evaluation for Signal H.
// Usage: eval2 <ontr> <predictor> <chunk>
// predictor: 0 delta, 1 damp2, 2 damp3, 3 ewma128_T48, 4 ewma128_T64, 5 softkalman
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef struct { const int16_t *s; uint32_t n; } Read;
static Read *reads;
static uint64_t n_reads, total_samples;

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void load(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(sz);
    if (fread(buf, 1, sz, f) != (size_t)sz) exit(1);
    fclose(f);
    n_reads = *(uint64_t *)(buf + 8);
    reads = calloc(n_reads, sizeof(Read));
    uint64_t pos = 16;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint32_t n = rd32(buf + pos + 50);
        reads[r].s = (const int16_t *)(buf + pos + 54);
        reads[r].n = n; total_samples += n;
        pos += 54 + (uint64_t)n * 2;
    }
}
static inline uint32_t zigzag(int32_t r) { return r >= 0 ? (uint32_t)(r << 1) : (uint32_t)((-r << 1) - 1); }

typedef struct { int32_t level, x1, x2, act, age, prev_sign, prev_abs; } PState;
static const uint16_t WTAB[64] = {
    2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 5, 5, 6,
    7, 8, 9, 11, 13, 16, 19, 23, 29, 35, 43, 53, 64, 78, 94, 112,
    130, 150, 169, 186, 202, 215, 226, 234, 241, 245, 249, 251, 253, 254, 255, 255,
    255, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256,
};
static inline void pinit(PState *p, int16_t x0) {
    p->level = (int32_t)x0 << 8; p->x1 = x0; p->x2 = x0;
    p->act = 256; p->age = 100; p->prev_sign = 0; p->prev_abs = 16;
}
static inline int32_t pred_val(const PState *p, int id) {
    switch (id) {
        case 0: return p->x1;
        case 1: return p->x1 + ((p->x1 - p->x2) >> 2);
        case 2: return p->x1 + ((p->x1 - p->x2) >> 3);
        default: return (p->level + 128) >> 8;
    }
}
static inline void pupdate(PState *p, int id, int32_t x, int32_t ri) {
    p->x2 = p->x1; p->x1 = x;
    if (id <= 2) return;
    if (id == 3 || id == 4) {
        int32_t T = id == 3 ? 48 : 64;
        int32_t a = ri < 0 ? -ri : ri;
        if (a > T) p->level = x << 8;
        else { int32_t r = (x << 8) - p->level; p->level += r >> 1; }
        p->prev_abs = a;
        return;
    }
    int32_t pred = p->level;
    int32_t r = (x << 8) - pred;
    int32_t a = ri < 0 ? -ri : ri;
    int wi = a < 63 ? a : 63;
    int32_t w = WTAB[wi];
    int32_t g = 96 + ((w * 160) >> 8);
    p->level = pred + (int32_t)(((int64_t)r * g) >> 8);
    p->act += ((a << 4) - p->act) >> 3;
    if (w > 128) p->age = 0; else if (p->age < 65535) p->age += 1;
    p->prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
    p->prev_abs = a;
}

#define NB 16384
static uint64_t rice_bits_chunk(const uint32_t *hist, int maxbin, int *best_k) {
    uint64_t best = ~0ULL; int bk = 0;
    for (int k = 0; k <= 16; k++) {
        uint64_t bits = 0;
        for (int u = 0; u <= maxbin; u++) {
            uint32_t c = hist[u];
            if (!c) continue;
            uint32_t q = (uint32_t)u >> k;
            if (q >= 32) bits += (uint64_t)c * (32 + 1 + 17);
            else bits += (uint64_t)c * (q + 1 + k);
        }
        if (bits < best) { best = bits; bk = k; }
    }
    *best_k = bk;
    return best;
}
static double h0_bits(const uint64_t *hist, uint64_t count, int nbins) {
    double h = 0;
    for (int i = 0; i < nbins; i++) if (hist[i]) { double p = (double)hist[i] / (double)count; h -= p * log2(p); }
    return h * (double)count;
}

// context definitions:
// 0: none (1 ctx)
// 1: prev_abs bucket 4 (<8,<16,<32,>=32)
// 2: prev_abs bucket 8 (<4,<8,<12,<16,<24,<32,<48,>=48)
// 3: prev_abs bucket 4 x sign 2
// 4: prev_abs bucket 8 x sign 2
// 5: prev_abs bucket 4 x age2 (age<2)
// 6: prev_abs bucket 4 x sign2 x age2
// 7: act bucket 8 x age2 (softkalman only meaningful)
static inline int ctx_of(const PState *p, int id, int model) {
    int a = p->prev_abs;
    int b4 = a < 8 ? 0 : (a < 16 ? 1 : (a < 32 ? 2 : 3));
    int b8 = a < 4 ? 0 : (a < 8 ? 1 : (a < 12 ? 2 : (a < 16 ? 3 : (a < 24 ? 4 : (a < 32 ? 5 : (a < 48 ? 6 : 7))))));
    int sgn = p->prev_sign < 0 ? 1 : 0;
    int age2 = p->age < 2 ? 0 : 1;
    switch (model) {
        case 0: return 0;
        case 1: return b4;
        case 2: return b8;
        case 3: return b4 * 2 + sgn;
        case 4: return b8 * 2 + sgn;
        case 5: return b4 * 2 + age2;
        case 6: return b4 * 4 + sgn * 2 + age2;
        case 7: {
            int ab = p->act >> 4; if (ab > 63) ab = 63;
            static const uint8_t ACTB[64] = {0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7};
            return ACTB[ab] * 2 + age2;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: eval2 <ontr> <pred> <chunk>\n"); return 1; }
    load(argv[1]);
    int pid = atoi(argv[2]);
    uint64_t chunk = strtoull(argv[3], 0, 10);
    const char *pnames[] = {"delta","damp2","damp3","ewma128_T48","ewma128_T64","softkalman"};
    const char *pname = pid >= 0 && pid <= 5 ? pnames[pid] : "?";
    int nctxs[8] = {1,4,8,8,16,8,16,16};
    uint64_t *hist[8];
    for (int m = 0; m < 8; m++) hist[m] = calloc((size_t)nctxs[m] * NB, sizeof(uint64_t));
    uint64_t cnt[8][16]; memset(cnt, 0, sizeof(cnt));
    uint64_t rice1 = 0, rice2 = 0, rice4 = 0, hdr_bits = 0, coded = 0, nchunks = 0;
    uint32_t *ch = malloc(NB * sizeof(uint32_t));
    uint32_t *ch2 = malloc(2 * NB * sizeof(uint32_t));
    uint32_t *ch4 = malloc(4 * NB * sizeof(uint32_t));
    for (uint64_t r = 0; r < n_reads; r++) {
        const int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        uint32_t start = 0;
        while (start < n) {
            uint32_t end = start + (uint32_t)chunk; if (end > n) end = n;
            if (end - start <= 1) { start = end; continue; }
            PState p; pinit(&p, s[start]);
            memset(ch, 0, NB * sizeof(uint32_t));
            memset(ch2, 0, 2 * NB * sizeof(uint32_t));
            memset(ch4, 0, 4 * NB * sizeof(uint32_t));
            int mb = 0, mb2[2] = {0,0}, mb4[4] = {0,0,0,0};
            for (uint32_t i = start + 1; i < end; i++) {
                int32_t x = s[i];
                int32_t pred = pred_val(&p, pid);
                int32_t ri = x - pred;
                int c[8];
                for (int m = 0; m < 8; m++) c[m] = ctx_of(&p, pid, m);
                int pa = p.prev_abs;
                int b2 = pa < 16 ? 0 : 1;
                int b4 = pa < 8 ? 0 : (pa < 16 ? 1 : (pa < 32 ? 2 : 3));
                pupdate(&p, pid, x, ri);
                uint32_t u = zigzag(ri);
                if (u >= NB) u = NB - 1;
                if ((int)u > mb) mb = (int)u;
                ch[u]++;
                ch2[b2 * NB + u]++; if ((int)u > mb2[b2]) mb2[b2] = (int)u;
                ch4[b4 * NB + u]++; if ((int)u > mb4[b4]) mb4[b4] = (int)u;
                for (int m = 0; m < 8; m++) { hist[m][(size_t)c[m] * NB + u]++; cnt[m][c[m]]++; }
                coded++;
            }
            int bk;
            rice1 += rice_bits_chunk(ch, mb, &bk);
            for (int b = 0; b < 2; b++) { int bk2; rice2 += rice_bits_chunk(ch2 + b * NB, mb2[b], &bk2); }
            for (int b = 0; b < 4; b++) { int bk2; rice4 += rice_bits_chunk(ch4 + b * NB, mb4[b], &bk2); }
            hdr_bits += 16 + 8; // x0 + k
            nchunks++;
            start = end;
        }
    }
    double total = (double)total_samples;
    printf("pred=%s chunk=%llu samples=%llu chunks=%llu\n", pname, (unsigned long long)chunk, (unsigned long long)total_samples, (unsigned long long)nchunks);
    printf("  rice1=%.4f bits (%.0f B)  rice2=%.4f  rice4=%.4f\n",
           (double)(rice1 + hdr_bits) / total, (double)(rice1 + hdr_bits) / 8.0,
           (double)(rice2 + hdr_bits * 2) / total, (double)(rice4 + hdr_bits * 4) / total);
    const char *mnames[8] = {"H1","H4","H8","H4xS","H8xS","H4xA","H4xSxA","Hact8xA"};
    for (int m = 0; m < 8; m++) {
        double h = 0;
        for (int c = 0; c < nctxs[m]; c++) h += h0_bits(hist[m] + (size_t)c * NB, cnt[m][c], NB);
        printf("  %s=%.4f", mnames[m], h / total);
    }
    printf("\n");
    return 0;
}
