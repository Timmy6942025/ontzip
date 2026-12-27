/* dna_rans.c — order-3 static rANS coder for pure ACGT DNA streams.
 *
 * Usage: dna_rans enc <in.raw> <out.bin>
 *        dna_rans dec <in.bin> <out.raw>
 *
 * Input for enc: raw ASCII bytes in {A,C,G,T} (no newlines).
 * Output: "DR3\0" magic, u64 n, first min(3,n) bases raw, 64x4 u16 normalized
 * frequencies (sum 4096 per context), u32 final rANS state, rANS byte stream.
 * Context = previous 3 bases (0..63, A=0,C=1,G=2,T=3), initial context 0.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define M_BITS 12
#define M (1u << M_BITS)
#define RANS_L (1u << 23)
#define NCTX 64

static int base2i(int c) {
    switch (c) {
        case 'A': return 0;
        case 'C': return 1;
        case 'G': return 2;
        case 'T': return 3;
        default: return -1;
    }
}
static int i2base(int i) { static const char b[4] = {'A', 'C', 'G', 'T'}; return b[i]; }

static void normalize(uint64_t *cnt, uint16_t *freq) {
    uint64_t tot = cnt[0] + cnt[1] + cnt[2] + cnt[3];
    if (tot == 0) {
        for (int s = 0; s < 4; s++) freq[s] = M / 4;
        return;
    }
    uint32_t sum = 0;
    int best = 0;
    for (int s = 0; s < 4; s++) {
        uint64_t f = (cnt[s] * M + tot / 2) / tot;
        if (f < 1) f = 1;
        if (f >= M) f = M - 3;
        freq[s] = (uint16_t)f;
        sum += (uint32_t)f;
        if (cnt[s] > cnt[best]) best = s;
    }
    while (sum > M) {
        int s = 0;
        for (int i = 1; i < 4; i++) if (freq[i] > freq[s]) s = i;
        if (freq[s] > 1) { freq[s]--; sum--; } else break;
    }
    while (sum < M) { freq[best]++; sum++; }
}

static uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc((size_t)n + 1);
    if (!buf) { fprintf(stderr, "oom\n"); exit(1); }
    if (n > 0 && fread(buf, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "read fail\n"); exit(1); }
    fclose(f);
    *len = (size_t)n;
    return buf;
}

static int do_enc(const char *inp, const char *outp) {
    size_t n;
    uint8_t *in = read_file(inp, &n);
    uint64_t cnt[NCTX][4];
    memset(cnt, 0, sizeof(cnt));
    int ctx = 0;
    for (size_t i = 0; i < n; i++) {
        int b = base2i(in[i]);
        if (b < 0) { fprintf(stderr, "non-ACGT byte %d at %zu\n", in[i], i); return 1; }
        if (i >= 3) cnt[ctx][b]++;
        ctx = ((ctx << 2) | b) & 63;
    }
    uint16_t freq[NCTX][4];
    for (int c = 0; c < NCTX; c++) normalize(cnt[c], freq[c]);
    /* encode in reverse */
    size_t cap = n + n / 4 + 1024;
    uint8_t *tmp = malloc(cap);
    size_t tn = 0;
    uint32_t state = RANS_L;
    ctx = 0;
    /* compute contexts forward first (store per-position context? n can be large;
       recompute by walking forward and storing ctx array of uint8) */
    uint8_t *ctxs = malloc(n ? n : 1);
    for (size_t i = 0; i < n; i++) {
        int b = base2i(in[i]);
        ctxs[i] = (uint8_t)ctx;
        ctx = ((ctx << 2) | b) & 63;
    }
    for (size_t i = n; i-- > 3;) {
        int b = base2i(in[i]);
        int c = ctxs[i];
        uint32_t f = freq[c][b];
        uint32_t cdf = 0;
        for (int s = 0; s < b; s++) cdf += freq[c][s];
        uint32_t x_max = ((RANS_L >> M_BITS) << 8) * f;
        while (state >= x_max) {
            if (tn >= cap) { cap *= 2; tmp = realloc(tmp, cap); }
            tmp[tn++] = (uint8_t)(state & 0xff);
            state >>= 8;
        }
        state = ((state / f) << M_BITS) + (state % f) + cdf;
    }
    FILE *o = fopen(outp, "wb");
    if (!o) { perror(outp); return 1; }
    fwrite("DR3\0", 1, 4, o);
    uint64_t nn = n;
    fwrite(&nn, 8, 1, o);
    uint8_t first[3] = {0, 0, 0};
    for (size_t i = 0; i < 3 && i < n; i++) first[i] = in[i];
    fwrite(first, 1, 3, o);
    fwrite(freq, sizeof(freq), 1, o);
    fwrite(&state, 4, 1, o);
    for (size_t i = tn; i-- > 0;) fputc(tmp[i], o);
    fclose(o);
    double bits = (double)(tn + 4) * 8.0 / (double)(n ? n : 1);
    fprintf(stderr, "dna_rans enc: %zu bases -> %zu bytes (%.4f bits/base)\n", n, tn + 4 + 4 + 8 + 3 + sizeof(freq), bits);
    free(in); free(tmp); free(ctxs);
    return 0;
}

static int do_dec(const char *inp, const char *outp) {
    size_t n;
    uint8_t *in = read_file(inp, &n);
    if (n < 4 + 8 + 3 + sizeof(uint16_t) * NCTX * 4 + 4 || memcmp(in, "DR3\0", 4) != 0) {
        fprintf(stderr, "bad dna_rans input\n"); return 1;
    }
    size_t p = 4;
    uint64_t nn;
    memcpy(&nn, in + p, 8); p += 8;
    uint8_t first[3];
    memcpy(first, in + p, 3); p += 3;
    uint16_t freq[NCTX][4];
    memcpy(freq, in + p, sizeof(freq)); p += sizeof(freq);
    uint32_t state;
    memcpy(&state, in + p, 4); p += 4;
    uint8_t *out = malloc(nn ? (size_t)nn : 1);
    for (size_t i = 0; i < 3 && i < nn; i++) out[i] = first[i];
    int ctx = 0;
    for (size_t i = 0; i < 3 && i < nn; i++) ctx = ((ctx << 2) | base2i(first[i])) & 63;
    for (uint64_t i = 3; i < nn; i++) {
        uint32_t slot = state & (M - 1);
        uint32_t cdf = 0;
        int s = 0;
        for (; s < 4; s++) {
            if (slot < cdf + freq[ctx][s]) break;
            cdf += freq[ctx][s];
        }
        if (s >= 4) { fprintf(stderr, "decode error at %llu\n", (unsigned long long)i); return 1; }
        state = freq[ctx][s] * (state >> M_BITS) + slot - cdf;
        while (state < RANS_L) {
            if (p >= n) { fprintf(stderr, "truncated\n"); return 1; }
            state = (state << 8) | in[p++];
        }
        out[i] = (uint8_t)i2base(s);
        ctx = ((ctx << 2) | s) & 63;
    }
    FILE *o = fopen(outp, "wb");
    if (!o) { perror(outp); return 1; }
    if (nn) fwrite(out, 1, (size_t)nn, o);
    fclose(o);
    free(in); free(out);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: %s enc|dec in out\n", argv[0]); return 2; }
    if (strcmp(argv[1], "enc") == 0) return do_enc(argv[2], argv[3]);
    if (strcmp(argv[1], "dec") == 0) return do_dec(argv[2], argv[3]);
    fprintf(stderr, "unknown mode\n");
    return 2;
}
