// Predictor + entropy evaluation for Signal H (fast decode architecture).
// Usage: eval <signal_subset.ontr> [chunk_size]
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
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(sz);
    if (fread(buf, 1, sz, f) != (size_t)sz) { fprintf(stderr, "short read\n"); exit(1); }
    fclose(f);
    if (memcmp(buf, "ONTR", 4) != 0) { fprintf(stderr, "bad magic\n"); exit(1); }
    n_reads = *(uint64_t *)(buf + 8);
    reads = calloc(n_reads, sizeof(Read));
    uint64_t pos = 16;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint32_t n = rd32(buf + pos + 50);
        reads[r].s = (const int16_t *)(buf + pos + 54);
        reads[r].n = n;
        total_samples += n;
        pos += 54 + (uint64_t)n * 2;
    }
}

static inline int32_t zigzag(int32_t r) { return r >= 0 ? (r << 1) : ((-r << 1) - 1); }

// Predictor state
typedef struct {
    int32_t level;   // Q8
    int32_t x1, x2;
    int32_t act, age, prev_sign, prev_abs;
} PState;

static const uint16_t WTAB[64] = {
    2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 5, 5, 6,
    7, 8, 9, 11, 13, 16, 19, 23, 29, 35, 43, 53, 64, 78, 94, 112,
    130, 150, 169, 186, 202, 215, 226, 234, 241, 245, 249, 251, 253, 254, 255, 255,
    255, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256,
};

static inline void pinit(PState *p, int16_t x0) {
    p->level = (int32_t)x0 << 8;
    p->x1 = x0; p->x2 = x0;
    p->act = 256; p->age = 100; p->prev_sign = 0; p->prev_abs = 16;
}

// predictor ids:
// 0 delta
// 1 damp1: x1 + ((x1-x2)>>1)
// 2 damp2: x1 + ((x1-x2)>>2)
// 3 damp3: x1 + ((x1-x2)>>3)
// 4 ewma g=128 no reset
// 5 ewma g=128 T=48
// 6 ewma g=128 T=64
// 7 ewma g=128 T=96
// 8 ewma g=192 T=64 (r - (r>>2))
// 9 ewma g=96 T=64 ((r>>1)+(r>>2))
// 10 ewma g=64 T=64 (r>>2)
// 11 softkalman (reference)
// 12 ewma g=128 T=64 with 2-step reset? (level = x<<8, plus prev)
static inline int32_t pred_val(const PState *p, int id) {
    switch (id) {
        case 0: return p->x1;
        case 1: return p->x1 + ((p->x1 - p->x2) >> 1);
        case 2: return p->x1 + ((p->x1 - p->x2) >> 2);
        case 3: return p->x1 + ((p->x1 - p->x2) >> 3);
        default: return (p->level + 128) >> 8;
    }
}

static inline void pupdate(PState *p, int id, int32_t x, int32_t ri) {
    p->x2 = p->x1; p->x1 = x;
    switch (id) {
        case 0: case 1: case 2: case 3: return;
        case 4: { int32_t r = (x << 8) - p->level; p->level += r >> 1; return; }
        case 5: case 6: case 7: {
            int32_t T = id == 5 ? 48 : (id == 6 ? 64 : 96);
            int32_t a = ri < 0 ? -ri : ri;
            if (a > T) p->level = x << 8;
            else { int32_t r = (x << 8) - p->level; p->level += r >> 1; }
            return;
        }
        case 8: {
            int32_t a = ri < 0 ? -ri : ri;
            if (a > 64) p->level = x << 8;
            else { int32_t r = (x << 8) - p->level; p->level += r - (r >> 2); }
            return;
        }
        case 9: {
            int32_t a = ri < 0 ? -ri : ri;
            if (a > 64) p->level = x << 8;
            else { int32_t r = (x << 8) - p->level; p->level += (r >> 1) + (r >> 2); }
            return;
        }
        case 10: {
            int32_t a = ri < 0 ? -ri : ri;
            if (a > 64) p->level = x << 8;
            else { int32_t r = (x << 8) - p->level; p->level += r >> 2; }
            return;
        }
        case 11: {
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
            return;
        }
    }
}

// Rice cost for a chunk given histogram of u (u < 65536; escape q>=32)
#define NB 16384
static uint64_t rice_bits_chunk(const uint32_t *hist, int maxbin, uint64_t count, int *best_k) {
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
    for (int i = 0; i < nbins; i++) {
        if (hist[i]) { double p = (double)hist[i] / (double)count; h -= p * log2(p); }
    }
    return h * (double)count;
}

static void eval_predictor(int id, const char *name, uint64_t chunk) {
    uint64_t rice_bits = 0, rice_hdr_bits = 0, nchunks = 0, coded = 0;
    uint64_t hist_all[NB]; memset(hist_all, 0, sizeof(hist_all));
    uint64_t hist4[4][NB]; memset(hist4, 0, sizeof(hist4));
    uint64_t cnt4[4] = {0,0,0,0};
    uint64_t rice_bits4 = 0;
    // per-chunk histograms
    uint32_t *ch = malloc(NB * sizeof(uint32_t));
    uint32_t *ch4 = malloc(4 * NB * sizeof(uint32_t));
    for (uint64_t r = 0; r < n_reads; r++) {
        const int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        uint32_t start = 0;
        while (start < n) {
            uint32_t end = start + (uint32_t)chunk; if (end > n) end = n;
            if (end - start <= 1) { start = end; continue; }
            PState p; pinit(&p, s[start]);
            memset(ch, 0, NB * sizeof(uint32_t));
            memset(ch4, 0, 4 * NB * sizeof(uint32_t));
            int maxbin = 0; int maxbin4[4] = {0,0,0,0};
            uint64_t c4[4] = {0,0,0,0};
            uint32_t prev_abs = 16;
            for (uint32_t i = start + 1; i < end; i++) {
                int32_t x = s[i];
                int32_t pred = pred_val(&p, id);
                int32_t ri = x - pred;
                pupdate(&p, id, x, ri);
                uint32_t u = (uint32_t)zigzag(ri);
                if (u >= NB) u = NB - 1;
                if ((int)u > maxbin) maxbin = (int)u;
                ch[u]++; hist_all[u]++; coded++;
                int b = prev_abs < 8 ? 0 : (prev_abs < 16 ? 1 : (prev_abs < 32 ? 2 : 3));
                ch4[b * NB + u]++; hist4[b][u]++; cnt4[b]++; if ((int)u > maxbin4[b]) maxbin4[b] = (int)u;
                prev_abs = ri < 0 ? -ri : ri;
            }
            int bk; rice_bits += rice_bits_chunk(ch, maxbin, end - start - 1, &bk);
            for (int b = 0; b < 4; b++) {
                int bk2; rice_bits4 += rice_bits_chunk(ch4 + b * NB, maxbin4[b], c4[b], &bk2);
            }
            nchunks++;
            rice_hdr_bits += 16 + 8; // x0 + k per chunk (approx)
            start = end;
        }
    }
    free(ch); free(ch4);
    double h0 = h0_bits(hist_all, coded, NB);
    double h4 = 0; for (int b = 0; b < 4; b++) h4 += h0_bits(hist4[b], cnt4[b], NB);
    double total = (double)total_samples;
    printf("%-22s chunk=%-6llu bytes_rice=%9.0f bits=%.4f  rice4=%.4f  H0=%.4f H4=%.4f  (coded=%llu chunks=%llu)\n",
           name, (unsigned long long)chunk,
           (rice_bits + rice_hdr_bits) / 8.0, (double)(rice_bits + rice_hdr_bits) / total,
           (double)rice_bits4 / total, h0 / total, h4 / total,
           (unsigned long long)coded, (unsigned long long)nchunks);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: eval <ontr> [chunk]\n"); return 1; }
    load(argv[1]);
    uint64_t chunk = argc >= 3 ? strtoull(argv[2], 0, 10) : 4096;
    printf("reads=%llu samples=%llu chunk=%llu\n", (unsigned long long)n_reads, (unsigned long long)total_samples, (unsigned long long)chunk);
    struct { int id; const char *name; } ps[] = {
        {0, "delta"}, {1, "damp1"}, {2, "damp2"}, {3, "damp3"},
        {4, "ewma128_nr"}, {5, "ewma128_T48"}, {6, "ewma128_T64"}, {7, "ewma128_T96"},
        {8, "ewma192_T64"}, {9, "ewma96_T64"}, {10, "ewma64_T64"}, {11, "softkalman"},
    };
    for (unsigned i = 0; i < sizeof(ps)/sizeof(ps[0]); i++) eval_predictor(ps[i].id, ps[i].name, chunk);
    return 0;
}
