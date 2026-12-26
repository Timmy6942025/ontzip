// Predictor + rANS/Rice exact cost evaluation for Signal H.
// Usage: eval3 <ontr> <predictor> <chunk> [block_samples]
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

typedef struct { int32_t level, prev_abs, prev_sign, age, x1, x2; } PState;
static inline void pinit(PState *p, int16_t x0) {
    p->level = (int32_t)x0 << 8; p->prev_abs = 16; p->prev_sign = 0; p->age = 100;
    p->x1 = x0; p->x2 = x0;
}
// predictor ids:
// 0 delta
// 1 damp2
// 2 ewma128 T48
// 3 ewma128 T40
// 4 ewma128 T56
// 5 ewma128 T32
// 6 ewma160 T48  (r>>1 + r>>3)
// 7 ewma192 T48  (r - r>>2)
// 8 ewma128 T48 + two-level: |ri|>T2=128 -> x<<8; |ri|>T=48 -> r - r>>2; else r>>1
// 9 ewma128 T48 + age/sign tracked (same as 2 but age reset on step)
// 10 ewma128 T48 with level = pred + r>>1, reset to x<<8 (same as 2)
// 11 ewma128 T48 with reset to (x<<8) and prev_abs=16
static inline int32_t pred_val(const PState *p, int id) {
    switch (id) {
        case 0: return p->x1;
        case 1: return p->x1 + ((p->x1 - p->x2) >> 2);
        default: return (p->level + 128) >> 8;
    }
}
static inline void pupdate(PState *p, int id, int32_t x, int32_t ri) {
    p->x2 = p->x1; p->x1 = x;
    if (id == 0 || id == 1) { p->prev_abs = ri < 0 ? -ri : ri; p->prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0); return; }
    int32_t a = ri < 0 ? -ri : ri;
    int32_t T = 48;
    if (id == 3) T = 40; else if (id == 4) T = 56; else if (id == 5) T = 32;
    int32_t r = (x << 8) - p->level;
    if (id == 8) {
        if (a > 128) p->level = x << 8;
        else if (a > 48) p->level += r - (r >> 2);
        else p->level += r >> 1;
    } else if (a > T) {
        p->level = x << 8;
    } else if (id == 6) {
        p->level += (r >> 1) + (r >> 3);
    } else if (id == 7) {
        p->level += r - (r >> 2);
    } else {
        p->level += r >> 1;
    }
    if (id == 9) { if (a > T) p->age = 0; else if (p->age < 65535) p->age++; }
    p->prev_abs = a;
    p->prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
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

// Context models (all computed from pre-sample state):
// 0: 1 ctx
// 1: prev_abs 4 buckets (<8,<16,<32,>=32)
// 2: prev_abs 8 buckets (<4,<8,<12,<16,<24,<32,<48,>=48)
// 3: prev_abs 4 x sign 2
// 4: prev_abs 4 x age2 (age<2)
// 5: prev_abs 4 x sign2 x age2
// 6: prev_abs 8 x sign2
static inline int ctx_of(const PState *p, int model) {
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
        case 4: return b4 * 2 + age2;
        case 5: return b4 * 4 + sgn * 2 + age2;
        case 6: return b8 * 2 + sgn;
    }
    return 0;
}
static const int NCTX[7] = {1,4,8,8,8,16,16};

// Exact rANS cost with quantized 12-bit frequencies, alphabet NSYM (last = escape).
// Returns total bits (symbols + escape raw bits) and table bytes estimate.
static double rans_cost(const uint64_t *hist, int nsym, uint64_t count, uint64_t *esc_count, int esc_bits) {
    // normalize to 4096 with min 1 for nonzero
    uint64_t total = 0; int nz = 0;
    for (int s = 0; s < nsym; s++) { total += hist[s]; if (hist[s]) nz++; }
    if (total == 0) return 0;
    uint32_t freq[1024];
    uint64_t R = 4096 - nz;
    uint64_t sum = 0;
    double rem[1024];
    for (int s = 0; s < nsym; s++) {
        if (hist[s]) {
            double prod = (double)hist[s] * (double)R / (double)total;
            uint32_t fl = (uint32_t)prod;
            freq[s] = 1 + fl;
            rem[s] = prod - (double)fl;
            sum += freq[s];
        } else { freq[s] = 0; rem[s] = 0; }
    }
    while (sum < 4096) {
        int best = -1; double bv = -1;
        for (int s = 0; s < nsym; s++) if (hist[s] && rem[s] > bv) { bv = rem[s]; best = s; }
        if (best < 0) break;
        freq[best]++; rem[best] = -1; sum++;
    }
    double bits = 0;
    for (int s = 0; s < nsym; s++) {
        if (hist[s]) bits += (double)hist[s] * log2(4096.0 / (double)freq[s]);
    }
    if (esc_count) *esc_count = hist[nsym - 1];
    bits += (double)hist[nsym - 1] * (double)esc_bits;
    return bits;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: eval3 <ontr> <pred> <chunk> [block_samples]\n"); return 1; }
    load(argv[1]);
    int pid = atoi(argv[2]);
    uint64_t chunk = strtoull(argv[3], 0, 10);
    uint64_t block_samples = argc >= 5 ? strtoull(argv[4], 0, 10) : 0; // 0 = whole corpus
    const char *pnames[] = {"delta","damp2","ewma128_T48","ewma128_T40","ewma128_T56","ewma128_T32","ewma160_T48","ewma192_T48","ewma2lvl","ewma128_T48_age"};
    const char *pname = pid >= 0 && pid <= 9 ? pnames[pid] : "?";
    uint64_t *hist[7];
    for (int m = 0; m < 7; m++) hist[m] = calloc((size_t)NCTX[m] * NB, sizeof(uint64_t));
    uint64_t cnt[7][16]; memset(cnt, 0, sizeof(cnt));
    uint64_t rice1 = 0, rice2 = 0, rice4 = 0, hdr_bits = 0, coded = 0, nchunks = 0;
    uint32_t *ch = malloc(NB * sizeof(uint32_t));
    uint32_t *ch2 = malloc(2 * NB * sizeof(uint32_t));
    uint32_t *ch4 = malloc(4 * NB * sizeof(uint32_t));
    // per-block rANS histograms (for table overhead): 4 contexts, 256 and 512 symbols
    uint64_t *bh256 = NULL, *bh512 = NULL;
    uint64_t bcount = 0, nblocks = 0;
    uint64_t *bhist256 = calloc((size_t)4 * 256, sizeof(uint64_t));
    uint64_t *bhist512 = calloc((size_t)4 * 512, sizeof(uint64_t));
    uint64_t *bhist256_8 = calloc((size_t)8 * 256, sizeof(uint64_t));
    double rans_bits_256 = 0, rans_bits_512 = 0, rans_bits_256_8 = 0;
    uint64_t esc256 = 0, esc512 = 0, esc256_8 = 0;
    uint64_t table_bytes = 0;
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
                int c[7];
                for (int m = 0; m < 7; m++) c[m] = ctx_of(&p, m);
                int pa = p.prev_abs;
                int b2 = pa < 16 ? 0 : 1;
                int b4 = pa < 8 ? 0 : (pa < 16 ? 1 : (pa < 32 ? 2 : 3));
                pupdate(&p, pid, x, ri);
                uint32_t u = zigzag(ri);
                // rANS block histograms (4 ctx, 256/512 syms)
                int c4 = c[1];
                int s256 = u < 255 ? (int)u : 255;
                int s512 = u < 511 ? (int)u : 511;
                bhist256[c4 * 256 + s256]++; if (s256 == 255) esc256++;
                bhist512[c4 * 512 + s512]++; if (s512 == 511) esc512++;
                int c8 = c[2];
                int s256b = u < 255 ? (int)u : 255;
                bhist256_8[c8 * 256 + s256b]++; if (s256b == 255) esc256_8++;
                bcount++;
                if (u >= NB) u = NB - 1;
                if ((int)u > mb) mb = (int)u;
                ch[u]++;
                ch2[b2 * NB + u]++; if ((int)u > mb2[b2]) mb2[b2] = (int)u;
                ch4[b4 * NB + u]++; if ((int)u > mb4[b4]) mb4[b4] = (int)u;
                for (int m = 0; m < 7; m++) { hist[m][(size_t)c[m] * NB + u]++; cnt[m][c[m]]++; }
                coded++;
                if (block_samples && bcount >= block_samples) {
                    for (int cc = 0; cc < 4; cc++) {
                        rans_bits_256 += rans_cost(bhist256 + cc * 256, 256, 0, NULL, 17);
                        rans_bits_512 += rans_cost(bhist512 + cc * 512, 512, 0, NULL, 17);
                    }
                    for (int cc = 0; cc < 8; cc++) rans_bits_256_8 += rans_cost(bhist256_8 + cc * 256, 256, 0, NULL, 17);
                    memset(bhist256, 0, 4 * 256 * sizeof(uint64_t));
                    memset(bhist512, 0, 4 * 512 * sizeof(uint64_t));
                    memset(bhist256_8, 0, 8 * 256 * sizeof(uint64_t));
                    table_bytes += 4 * (256 + 32) + 4 * (512 + 32) + 8 * (256 + 32); // rough
                    bcount = 0; nblocks++;
                }
            }
            int bk;
            rice1 += rice_bits_chunk(ch, mb, &bk);
            for (int b = 0; b < 2; b++) { int bk2; rice2 += rice_bits_chunk(ch2 + b * NB, mb2[b], &bk2); }
            for (int b = 0; b < 4; b++) { int bk2; rice4 += rice_bits_chunk(ch4 + b * NB, mb4[b], &bk2); }
            hdr_bits += 16 + 8;
            nchunks++;
            start = end;
        }
    }
    if (bcount > 0) {
        for (int cc = 0; cc < 4; cc++) {
            rans_bits_256 += rans_cost(bhist256 + cc * 256, 256, 0, NULL, 17);
            rans_bits_512 += rans_cost(bhist512 + cc * 512, 512, 0, NULL, 17);
        }
        for (int cc = 0; cc < 8; cc++) rans_bits_256_8 += rans_cost(bhist256_8 + cc * 256, 256, 0, NULL, 17);
        nblocks++;
    }
    double total = (double)total_samples;
    printf("pred=%s chunk=%llu block=%llu samples=%llu chunks=%llu\n", pname, (unsigned long long)chunk, (unsigned long long)block_samples, (unsigned long long)total_samples, (unsigned long long)nchunks);
    printf("  rice1=%.4f (%.0f B)  rice2=%.4f  rice4=%.4f\n",
           (double)(rice1 + hdr_bits) / total, (double)(rice1 + hdr_bits) / 8.0,
           (double)(rice2 + hdr_bits * 2) / total, (double)(rice4 + hdr_bits * 4) / total);
    const char *mnames[7] = {"H1","H4","H8","H4xS","H4xA","H4xSxA","H8xS"};
    for (int m = 0; m < 7; m++) {
        double h = 0;
        for (int c = 0; c < NCTX[m]; c++) h += h0_bits(hist[m] + (size_t)c * NB, cnt[m][c], NB);
        printf("  %s=%.4f", mnames[m], h / total);
    }
    printf("\n  rANS256_4ctx=%.4f (esc=%.3f%%)  rANS512_4ctx=%.4f (esc=%.3f%%)  rANS256_8ctx=%.4f (esc=%.3f%%)  blocks=%llu\n",
           rans_bits_256 / total, 100.0 * esc256 / coded,
           rans_bits_512 / total, 100.0 * esc512 / coded,
           rans_bits_256_8 / total, 100.0 * esc256_8 / coded,
           (unsigned long long)nblocks);
    return 0;
}
