// Extra-bit entropy analysis for SCM1 symbolization.
#include "scm_pred.h"

static inline int eb_of2(uint32_t sym) {
    if (sym < 7) return 0; if (sym < 31) return 1; if (sym < 47) return 2; if (sym < 63) return 3;
    if (sym < 79) return 4; if (sym < 95) return 5; if (sym < 111) return 6; if (sym < 127) return 7;
    if (sym < 143) return 8; return 32;
}
static inline uint32_t eb_val(int32_t ri, uint32_t sym) {
    int32_t a = ri < 0 ? -ri : ri;
    if (sym < 7) return 0;
    if (sym < 31) return (uint32_t)(a - 4) & 1;
    if (sym < 47) return (uint32_t)(a - 28) & 3;
    if (sym < 63) return (uint32_t)(a - 60) & 7;
    if (sym < 79) return (uint32_t)(a - 124) & 15;
    if (sym < 95) return (uint32_t)(a - 252) & 31;
    if (sym < 111) return (uint32_t)(a - 508) & 63;
    if (sym < 127) return (uint32_t)(a - 1020) & 127;
    if (sym < 143) return (uint32_t)(a - 2044) & 255;
    return (uint32_t)ri;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    size_t cap = c.total;
    uint8_t *sym = malloc(cap), *lvb = malloc(cap), *ageb = malloc(cap), *prevb = malloc(cap), *volb = malloc(cap);
    uint8_t *eb = malloc(cap), *ebv = malloc(cap);
    size_t pos = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        ReadSigma rs = read_sigma(s, n);
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        int32_t vq = 0;
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = x - pred_round(&p);
            uint32_t sy = sym_of(ri);
            sym[pos] = (uint8_t)sy;
            int64_t d = (int64_t)(p.level >> 8) - p.mean;
            int64_t dn = (d * 16 * p.inv_std) >> 20;
            int64_t dc = dn < -32 ? -32 : dn > 31 ? 31 : dn;
            lvb[pos] = ST_LV_TAB[(dc + 32) & 63];
            ageb[pos] = (uint8_t)(p.age < 1 ? 0 : p.age < 2 ? 1 : p.age < 3 ? 2 : p.age < 4 ? 3 : p.age < 8 ? 4 : p.age < 16 ? 5 : p.age < 32 ? 6 : p.age < 64 ? 7 : 8);
            int32_t a = p.prev < 0 ? -p.prev : p.prev;
            prevb[pos] = (uint8_t)(a < 6 ? 0 : a < 12 ? 1 : a < 24 ? 2 : a < 48 ? 3 : 4);
            volb[pos] = (uint8_t)(vq < 20 ? 0 : vq < 32 ? 1 : vq < 48 ? 2 : vq < 72 ? 3 : vq < 112 ? 4 : vq < 180 ? 5 : 6);
            eb[pos] = (uint8_t)eb_of2(sy);
            ebv[pos] = (uint8_t)eb_val(ri, sy);
            pred_update(&p, x, ri);
            int32_t aa = ri < 0 ? -ri : ri;
            vq = (vq * 9 + aa * 4 + 5) / 10;
            pos++;
        }
    }
    size_t N = pos;
    // compute H(extra bits | sym, bitpos, extra context) by summing binary entropies per (sym, bitpos, ctx)
    // contexts: 0 = none, 1 = lvb, 2 = lvb+ageb, 3 = lvb+prevb, 4 = lvb+volb, 5 = lvb+ageb+prevb
    for (int mode = 0; mode < 6; mode++) {
        int nctx = 144 * 8;
        if (mode == 1) nctx *= 6;
        if (mode == 2) nctx *= 6 * 9;
        if (mode == 3) nctx *= 6 * 5;
        if (mode == 4) nctx *= 6 * 7;
        if (mode == 5) nctx *= 6 * 9 * 5;
        uint32_t *cnt0 = calloc((size_t)nctx, sizeof(uint32_t));
        uint32_t *cnt1 = calloc((size_t)nctx, sizeof(uint32_t));
        for (size_t i = 0; i < N; i++) {
            int e = eb[i]; if (e == 0) continue;
            for (int b = 0; b < e; b++) {
                uint32_t c = (uint32_t)sym[i] * 8 + b;
                if (mode == 1) c = c * 6 + lvb[i];
                else if (mode == 2) c = (c * 6 + lvb[i]) * 9 + ageb[i];
                else if (mode == 3) c = (c * 6 + lvb[i]) * 5 + prevb[i];
                else if (mode == 4) c = (c * 6 + lvb[i]) * 7 + volb[i];
                else if (mode == 5) c = ((c * 6 + lvb[i]) * 9 + ageb[i]) * 5 + prevb[i];
                if ((ebv[i] >> b) & 1) cnt1[c]++; else cnt0[c]++;
            }
        }
        double bits = 0; size_t tot = 0;
        for (int i = 0; i < nctx; i++) {
            uint32_t a = cnt0[i], b = cnt1[i]; if (a + b == 0) continue;
            double n = (double)(a + b);
            if (a) bits -= a * log2(a / n);
            if (b) bits -= b * log2(b / n);
            tot += a + b;
        }
        printf("mode %d: extra-bit entropy = %.4f bits/sample (total extra bits %zu)\n", mode, bits / N, tot);
        free(cnt0); free(cnt1);
    }
    return 0;
}
