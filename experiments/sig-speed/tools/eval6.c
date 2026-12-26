// Sweep rANS table bits x alphabet x contexts for int EWMA predictor.
// Usage: eval6 <ontr> <chunk> <block_samples>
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

static double rans_cost(const uint64_t *hist, int nsym, int tbits, int esc_bits, uint64_t *esc_out) {
    uint64_t total = 0; int nz = 0;
    for (int s = 0; s < nsym; s++) { total += hist[s]; if (hist[s]) nz++; }
    if (total == 0) return 0;
    uint32_t T = 1u << tbits;
    uint32_t freq[2048];
    uint64_t R = T - nz, sum = 0;
    double rem[2048];
    for (int s = 0; s < nsym; s++) {
        if (hist[s]) {
            double prod = (double)hist[s] * (double)R / (double)total;
            uint32_t fl = (uint32_t)prod;
            freq[s] = 1 + fl; rem[s] = prod - (double)fl; sum += freq[s];
        } else { freq[s] = 0; rem[s] = 0; }
    }
    while (sum < T) {
        int best = -1; double bv = -1;
        for (int s = 0; s < nsym; s++) if (hist[s] && rem[s] > bv) { bv = rem[s]; best = s; }
        if (best < 0) break;
        freq[best]++; rem[best] = -1; sum++;
    }
    double bits = 0;
    for (int s = 0; s < nsym; s++) if (hist[s]) bits += (double)hist[s] * log2((double)T / (double)freq[s]);
    bits += (double)hist[nsym - 1] * (double)esc_bits;
    if (esc_out) *esc_out = hist[nsym - 1];
    return bits;
}

#define NALPH 6
static const int alphs[NALPH] = {256, 384, 512, 640, 768, 1024};
#define NCTXM 3
static const int nctx[NCTXM] = {4, 8, 16};
static const char *mn[NCTXM] = {"4ctx", "8ctx(4xS)", "16ctx(4xSxA)"};

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: eval6 <ontr> <chunk> <block_samples>\n"); return 1; }
    load(argv[1]);
    uint64_t chunk = strtoull(argv[2], 0, 10);
    uint64_t block_samples = strtoull(argv[3], 0, 10);
    uint64_t *hist[NCTXM][NALPH];
    for (int m = 0; m < NCTXM; m++) for (int a = 0; a < NALPH; a++) hist[m][a] = calloc((size_t)nctx[m] * alphs[a], sizeof(uint64_t));
    double bits[NCTXM][NALPH][3] = {{{0}}};
    uint64_t esc[NCTXM][NALPH] = {{0}};
    uint64_t bcount = 0, nblocks = 0, coded = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        const int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        uint32_t start = 0;
        while (start < n) {
            uint32_t end = start + (uint32_t)chunk; if (end > n) end = n;
            if (end - start <= 1) { start = end; continue; }
            int32_t level = s[start];
            int32_t prev_abs = 16, prev_sign = 0, age = 100;
            for (uint32_t i = start + 1; i < end; i++) {
                int32_t x = s[i];
                int32_t ri = x - level;
                int b4 = prev_abs < 8 ? 0 : (prev_abs < 16 ? 1 : (prev_abs < 32 ? 2 : 3));
                int sgn = prev_sign < 0 ? 1 : 0;
                int age2 = age < 2 ? 0 : 1;
                int c[NCTXM] = { b4, b4 * 2 + sgn, b4 * 4 + sgn * 2 + age2 };
                uint32_t u = zigzag(ri);
                for (int m = 0; m < NCTXM; m++) for (int a = 0; a < NALPH; a++) {
                    int ns = alphs[a];
                    int sym = u < (uint32_t)(ns - 1) ? (int)u : ns - 1;
                    hist[m][a][(size_t)c[m] * ns + sym]++;
                }
                int32_t ab = ri < 0 ? -ri : ri;
                int step = ab > 40;
                level += step ? ri : (ri >> 1);
                if (step) age = 0; else if (age < 65535) age++;
                prev_abs = ab;
                prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
                coded++; bcount++;
                if (block_samples && bcount >= block_samples) {
                    for (int m = 0; m < NCTXM; m++) for (int a = 0; a < NALPH; a++) {
                        int ns = alphs[a];
                        for (int cc = 0; cc < nctx[m]; cc++) {
                            uint64_t e;
                            for (int tb = 0; tb < 3; tb++) bits[m][a][tb] += rans_cost(hist[m][a] + (size_t)cc * ns, ns, 12 + tb, 17, &e);
                            esc[m][a] += e;
                        }
                        memset(hist[m][a], 0, (size_t)nctx[m] * ns * sizeof(uint64_t));
                    }
                    nblocks++; bcount = 0;
                }
            }
            start = end;
        }
    }
    if (bcount > 0) {
        for (int m = 0; m < NCTXM; m++) for (int a = 0; a < NALPH; a++) {
            int ns = alphs[a];
            for (int cc = 0; cc < nctx[m]; cc++) {
                uint64_t e;
                for (int tb = 0; tb < 3; tb++) bits[m][a][tb] += rans_cost(hist[m][a] + (size_t)cc * ns, ns, 12 + tb, 17, &e);
                esc[m][a] += e;
            }
        }
        nblocks++;
    }
    double total = (double)total_samples;
    printf("chunk=%llu block=%llu blocks=%llu samples=%llu\n", (unsigned long long)chunk, (unsigned long long)block_samples, (unsigned long long)nblocks, (unsigned long long)total_samples);
    for (int m = 0; m < NCTXM; m++) {
        printf("%s:\n", mn[m]);
        for (int a = 0; a < NALPH; a++) {
            printf("  alph=%4d esc=%.3f%%  T12=%.4f (%.0f B)  T13=%.4f (%.0f B)  T14=%.4f (%.0f B)\n",
                   alphs[a], 100.0 * esc[m][a] / coded,
                   bits[m][a][0] / total, bits[m][a][0] / 8.0,
                   bits[m][a][1] / total, bits[m][a][1] / 8.0,
                   bits[m][a][2] / total, bits[m][a][2] / 8.0);
        }
    }
    return 0;
}
