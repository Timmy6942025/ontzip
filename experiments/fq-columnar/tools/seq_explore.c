// Sequence model exploration: order-k adaptive KT code length + match model stats.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

static uint8_t *seqbuf = NULL;
static size_t seqlen = 0, seqcap = 0;
static uint32_t *offsets = NULL; // start offset of each read
static uint32_t *lens = NULL;
static int nreads = 0;

static void add_read(const char *s, size_t n) {
    if (seqlen + n + 1 > seqcap) {
        seqcap = (seqcap ? seqcap * 2 : (1 << 20));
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

static inline int base2int(int c) {
    switch (c) {
        case 'A': return 0;
        case 'C': return 1;
        case 'G': return 2;
        case 'T': return 3;
        default: return 0;
    }
}

static double lgamma2(double x) { return lgamma(x) / log(2.0); }

int main(int argc, char **argv) {
    // read FASTQ from stdin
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
    fprintf(stderr, "reads=%d bases=%zu\n", nreads, seqlen);

    // ---- order-k adaptive KT code length ----
    for (int k = 4; k <= 10; k++) {
        size_t nctx = (size_t)1 << (2 * k);
        uint32_t *counts = calloc(nctx * 4, sizeof(uint32_t));
        uint32_t mask = (uint32_t)(nctx - 1);
        for (int r = 0; r < nreads; r++) {
            const uint8_t *s = seqbuf + offsets[r];
            uint32_t len = lens[r];
            uint32_t ctx = 0;
            for (uint32_t i = 0; i < len; i++) {
                int b = base2int(s[i]);
                if (i >= (uint32_t)k) counts[(size_t)ctx * 4 + b]++;
                ctx = ((ctx << 2) | (uint32_t)b) & mask;
            }
        }
        double bits = 0;
        size_t active = 0;
        for (size_t c = 0; c < nctx; c++) {
            uint32_t *cc = counts + c * 4;
            uint32_t tot = cc[0] + cc[1] + cc[2] + cc[3];
            if (!tot) continue;
            active++;
            bits += lgamma2(tot + 2.0) - lgamma2(2.0);
            for (int j = 0; j < 4; j++) if (cc[j]) bits -= lgamma2(cc[j] + 0.5) - lgamma2(0.5);
        }
        printf("order %2d: active=%8zu kt_bits/base=%.5f kt_bytes=%.0f\n", k, active, bits / seqlen, bits / 8.0);
        fflush(stdout);
        free(counts);
    }

    // ---- match model stats ----
    for (int k = 8; k <= 24; k += 4) {
        size_t hbits = 22;
        size_t hsize = (size_t)1 << hbits;
        uint32_t *ht = malloc(hsize * sizeof(uint32_t));
        memset(ht, 0xff, hsize * sizeof(uint32_t));
        uint64_t covered = 0, correct = 0, total = 0;
        uint64_t run_hist[33] = {0};
        uint64_t cur_run = 0;
        // conditional counts: order-8 ctx * 5 (match pred 0..3, none=4) * 4
        size_t nctx8 = 1 << 16;
        uint32_t *mc = calloc(nctx8 * 5 * 4, sizeof(uint32_t));
        uint64_t match_pred_hist[5] = {0};
        for (int r = 0; r < nreads; r++) {
            const uint8_t *s = seqbuf + offsets[r];
            uint32_t len = lens[r];
            uint32_t ctx8 = 0;
            uint32_t h = 0;
            uint64_t run = 0;
            for (uint32_t i = 0; i < len; i++) {
                int b = base2int(s[i]);
                int pred = -1;
                if (i >= (uint32_t)k) {
                    // hash of previous k bases: use rolling hash over last k bases
                    // compute from scratch for simplicity (k <= 24)
                    uint32_t hh = 2166136261u;
                    for (int j = k; j >= 1; j--) { hh ^= (uint32_t)base2int(s[i - j]); hh *= 16777619u; }
                    size_t slot = hh & (hsize - 1);
                    uint32_t cand = ht[slot];
                    if (cand != 0xffffffffu && cand >= (uint32_t)k && cand < i) {
                        // verify previous k bases match
                        int ok = 1;
                        for (int j = 1; j <= k; j++) if (s[cand - j] != s[i - j]) { ok = 0; break; }
                        if (ok) pred = base2int(s[cand]);
                    }
                    ht[slot] = i;
                }
                if (i >= 8) {
                    int mp = (pred >= 0) ? pred : 4;
                    mc[((size_t)ctx8 * 5 + mp) * 4 + b]++;
                    if (pred >= 0) {
                        covered++;
                        match_pred_hist[pred]++;
                        if (pred == b) { correct++; run++; } else { run = 0; }
                    } else {
                        match_pred_hist[4]++;
                        run = 0;
                    }
                    total++;
                }
                ctx8 = ((ctx8 << 2) | (uint32_t)b) & 0xffff;
            }
            if (run > 32) run = 32;
            run_hist[run]++;
        }
        double bits = 0;
        for (size_t c = 0; c < nctx8 * 5; c++) {
            uint32_t *cc = mc + c * 4;
            uint32_t tot = cc[0] + cc[1] + cc[2] + cc[3];
            if (!tot) continue;
            bits += lgamma2(tot + 2.0) - lgamma2(2.0);
            for (int j = 0; j < 4; j++) if (cc[j]) bits -= lgamma2(cc[j] + 0.5) - lgamma2(0.5);
        }
        printf("match k=%2d: coverage=%.4f acc=%.4f  H(base|ctx8,match)=%.5f bits/base (%.0f B)  pred_hist=[%llu,%llu,%llu,%llu,none=%llu]\n",
               k, (double)covered / total, covered ? (double)correct / covered : 0.0,
               bits / total, bits / 8.0,
               (unsigned long long)match_pred_hist[0], (unsigned long long)match_pred_hist[1],
               (unsigned long long)match_pred_hist[2], (unsigned long long)match_pred_hist[3],
               (unsigned long long)match_pred_hist[4]);
        fflush(stdout);
        free(ht); free(mc);
    }
    return 0;
}
