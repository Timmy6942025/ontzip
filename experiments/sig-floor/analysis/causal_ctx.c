// Port of Signal A (ontzip.signal.kalman) causal predictor to measure residual entropy,
// comb conditioning gain, and residual autocorrelation on the corpus.
#include "common.h"

static const uint64_t GAINS[64] = {
    25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL,
    283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL,
    523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL,
    738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL,
    932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL,
    1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL,
    1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL,
    1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL
};
static const uint8_t LVL_TAB[64] = {0,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5};
static const uint8_t MAG_TAB[64] = {0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4};

static inline int32_t ctx_of(uint32_t age, int32_t level, int32_t read_mean, int32_t prev, int32_t stepsign, int32_t inv_std) {
    int64_t d = (int64_t)((level >> 8) - read_mean);
    int64_t dn = (d * 16 * (int64_t)inv_std) >> 20;
    int64_t dnc = dn < -17 ? -17 : (dn > 16 ? 16 : dn);
    uint64_t lv = LVL_TAB[(dnc + 17) & 63];
    uint64_t base;
    if (age < 2) base = (uint64_t)age * 6 + lv;
    else if (age < 4) base = 12 + lv;
    else {
        uint64_t ao = age < 16 ? 0 : 1;
        int32_t a = prev < 0 ? -prev : prev;
        int32_t ac = a > 63 ? 63 : a;
        uint64_t mag = MAG_TAB[ac & 63];
        base = 18 + (ao * 5 + mag) * 6 + lv;
    }
    return (int32_t)(base * 2 + (stepsign < 0 ? 1 : 0));
}

static inline int sym_of(int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    int neg = ri < 0 ? 1 : 0;
    if (a <= 3) return a == 0 ? 0 : 1 + (a - 1) * 2 + neg;
    if (a < 28) return 7 + ((a - 4) >> 1) * 2 + neg;
    if (a < 60) return 31 + ((a - 28) >> 2) * 2 + neg;
    if (a < 124) return 47 + ((a - 60) >> 3) * 2 + neg;
    if (a < 252) return 63 + ((a - 124) >> 4) * 2 + neg;
    if (a < 508) return 79 + ((a - 252) >> 5) * 2 + neg;
    if (a < 1020) return 95 + ((a - 508) >> 6) * 2 + neg;
    if (a < 2044) return 111 + ((a - 1020) >> 7) * 2 + neg;
    if (a < 4092) return 127 + ((a - 2044) >> 8) * 2 + neg;
    return 143;
}

static uint64_t isqrt64(uint64_t n) {
    uint64_t x = n, r = 0, b = 1ULL << 62;
    while (b > x) b >>= 2;
    while (b != 0) {
        if (x >= r + b) { x -= r + b; r = (r >> 1) + b; } else { r >>= 1; }
        b >>= 2;
    }
    return r;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    printf("causal_ctx: reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, c.total);
    // residual arrays and contexts
    int16_t *res = malloc(sizeof(int16_t) * (c.total + 16));
    int32_t *ctx = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *predmod4 = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *predmod8 = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *predmod16 = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *readid = malloc(sizeof(int32_t) * (c.total + 16));
    size_t npos = 0;
    double s2 = 0, s4 = 0, s1 = 0, s3 = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        if (n == 0) continue;
        int16_t s0 = s[0];
        int64_t sum = 0; uint64_t sum2 = 0;
        for (uint32_t i = 0; i < n; i++) { int64_t v = s[i]; sum += v; sum2 += (uint64_t)(v * v); }
        int64_t mean_i = sum / (int64_t)n;
        int16_t mean16 = (int16_t)(mean_i < -32768 ? -32768 : (mean_i > 32767 ? 32767 : mean_i));
        uint64_t mean_sq = sum2 / n;
        uint64_t mu = (uint64_t)(mean_i * mean_i);
        uint64_t var = mean_sq > mu ? mean_sq - mu : 0;
        uint64_t std0 = isqrt64(var);
        uint16_t std_q = (uint16_t)(std0 < 1 ? 1 : (std0 > 65535 ? 65535 : std0));
        int32_t inv_std = 1048576 / (int32_t)std_q;
        uint32_t hist[1024] = {0};
        uint32_t total_d2 = 0;
        if (n >= 3) {
            uint64_t span = n - 2;
            uint64_t step = span > 8192 ? span / 8192 : 1;
            for (uint64_t j = 2; j < n; j += step) {
                int32_t d2 = (int32_t)s[j] - 2 * (int32_t)s[j-1] + (int32_t)s[j-2];
                int32_t a = d2 < 0 ? -d2 : d2;
                uint64_t b = a > 1023 ? 1023 : (uint64_t)a;
                hist[b]++; total_d2++;
            }
        }
        uint32_t med = 0;
        if (total_d2 > 0) {
            uint32_t half = (total_d2 + 1) / 2, cum = 0;
            for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = (uint32_t)b; break; } }
        }
        uint32_t sq0 = (med * 2421 + 500) / 1000;
        uint8_t sq = (uint8_t)(sq0 < 1 ? 1 : (sq0 > 255 ? 255 : sq0));
        int32_t sq32 = (int32_t)sq;
        int32_t T = (sq32 * 99 + 80) / 160;
        int32_t ramp0 = (sq32 * 3 + 5) / 10;
        int32_t ramp = ramp0 < 1 ? 1 : ramp0;
        int32_t inv_ramp = 32768 / ramp;
        int32_t t_lo = T - ramp, t_hi = T + ramp;
        int32_t mean32 = (int32_t)mean16;
        int32_t level = (int32_t)s0 << 8;
        int32_t slope = 0;
        uint32_t age = 0;
        int32_t prev = 0, stepsign = 1;
        for (uint32_t k = 1; k < n; k++) {
            int32_t x = (int32_t)s[k];
            int32_t cx = ctx_of(age, level, mean32, prev, stepsign, inv_std);
            int32_t pred = level + slope;
            int32_t rr = (x << 8) - pred;
            int32_t ri = (rr + 128) >> 8;
            int32_t pm4 = pred % 4; if (pm4 < 0) pm4 += 4;
            int32_t pm8 = pred % 8; if (pm8 < 0) pm8 += 8;
            int32_t pm16 = pred % 16; if (pm16 < 0) pm16 += 16;
            int32_t ri16 = ri > 32767 ? 32767 : (ri < -32768 ? -32768 : ri);
            res[npos] = (int16_t)ri16;
            ctx[npos] = cx; predmod4[npos] = pm4; predmod8[npos] = pm8; predmod16[npos] = pm16;
            readid[npos] = (int32_t)r;
            double ed = (double)ri;
            s1 += ed; s2 += ed * ed; s3 += ed * ed * ed; s4 += ed * ed * ed * ed;
            npos++;
            int32_t a = ri < 0 ? -ri : ri;
            int32_t w0 = ((a - t_lo) * inv_ramp) >> 8;
            int32_t w1 = a <= t_lo ? 0 : w0;
            int32_t w = a >= t_hi ? 256 : w1;
            uint32_t ag32 = age < 63 ? age : 63;
            uint64_t g = GAINS[ag32 & 63];
            int32_t k0 = (int32_t)(g & 4294967295ULL);
            int32_t k1 = (int32_t)(g >> 32);
            int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
            int32_t slp_u = slope + (int32_t)(((int64_t)ri * (int64_t)k1) >> 8);
            level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
            slope = slp_u - ((w * slp_u) >> 8);
            int reset = w > 128;
            age = reset ? 0 : age + 1;
            prev = reset ? 0 : ri;
            stepsign = reset ? (ri < 0 ? -1 : 1) : stepsign;
        }
    }
    printf("samples=%zu\n", npos);
    double mean = s1 / npos, var = s2 / npos - mean * mean;
    printf("res: mean=%.4f sigma=%.4f kurt=%.4f skew=%.4f\n", mean, sqrt(var), (s4 / npos) / (var * var), (s3 / npos) / pow(var, 1.5));
    // entropy helper
    #define ENT(name, ctxarr, nctx) do { \
        int m = 1601, lo = -800; \
        uint32_t *cnt = calloc((size_t)(nctx) * m, sizeof(uint32_t)); \
        uint32_t *tot = calloc(nctx, sizeof(uint32_t)); \
        size_t out = 0; \
        for (size_t i = 0; i < npos; i++) { int cc = (ctxarr)[i]; if (cc < 0) cc = 0; if (cc >= (nctx)) cc = (nctx) - 1; \
            int x = res[i]; if (x < lo || x > lo + m - 1) { out++; continue; } cnt[(size_t)cc * m + (x - lo)]++; tot[cc]++; } \
        double h = 0; size_t N = 0; \
        for (int cc = 0; cc < (nctx); cc++) { if (!tot[cc]) continue; double hc = 0; \
            for (int i = 0; i < m; i++) if (cnt[(size_t)cc * m + i]) { double p = (double)cnt[(size_t)cc * m + i] / tot[cc]; hc -= p * log2(p); } \
            h += hc * tot[cc]; N += tot[cc]; } \
        printf("%s: H=%.4f bits/sample (n=%zu, out=%zu)\\n", name, N ? h / N : 0.0, N, out); \
        free(cnt); free(tot); } while (0)
    ENT("H0(res)", readid, 1);
    ENT("H(res | ctx156)", ctx, 156);
    // combined contexts: ctx * 4 + predmod4, etc.
    int32_t *comb4 = malloc(sizeof(int32_t) * npos);
    int32_t *comb8 = malloc(sizeof(int32_t) * npos);
    int32_t *comb16 = malloc(sizeof(int32_t) * npos);
    for (size_t i = 0; i < npos; i++) {
        comb4[i] = ctx[i] * 4 + predmod4[i];
        comb8[i] = ctx[i] * 8 + predmod8[i];
        comb16[i] = ctx[i] * 16 + predmod16[i];
    }
    ENT("H(res | ctx156 x predmod4)", comb4, 156 * 4);
    ENT("H(res | ctx156 x predmod8)", comb8, 156 * 8);
    ENT("H(res | ctx156 x predmod16)", comb16, 156 * 16);
    // autocorrelation of causal residuals within reads (no demeaning)
    {
        int maxlag = 16;
        double num[17] = {0}, den = 0;
        size_t pos = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            uint32_t n = c.lens[r];
            if (n < 2) continue;
            for (uint32_t i = 0; i < n - 1; i++) { double e = res[pos + i]; den += e * e; }
            for (int lag = 1; lag <= maxlag; lag++) {
                for (uint32_t i = 0; i + lag < n - 1; i++) num[lag] += (double)res[pos + i] * res[pos + i + lag];
            }
            pos += n;
        }
        printf("causal residual autocorr lags 1..16: ");
        for (int lag = 1; lag <= maxlag; lag++) printf("%d:%.4f ", lag, num[lag] / den);
        printf("\n");
    }
    // per-read residual entropy weighted
    {
        double Hsum = 0; size_t N = 0;
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        size_t pos = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            uint32_t n = c.lens[r]; if (n < 2) { pos += n; continue; }
            memset(cnt, 0, 65536 * sizeof(uint32_t));
            for (uint32_t i = 0; i < n - 1; i++) cnt[(uint16_t)(res[pos + i] + 32768)]++;
            double h = 0;
            for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / (n - 1); h -= p * log2(p); }
            Hsum += h * (n - 1); N += n - 1; pos += n;
        }
        printf("H0 per-read (weighted)=%.4f bits/sample\n", Hsum / N);
        free(cnt);
    }
    // table size estimate for 156 vs 624 contexts
    {
        uint8_t *seen156 = calloc((size_t)156 * 144, 1);
        uint8_t *seen624 = calloc((size_t)624 * 144, 1);
        size_t nz156 = 0, nz624 = 0;
        for (size_t i = 0; i < npos; i++) {
            int sy = sym_of(res[i]);
            int c = ctx[i]; if (c < 0) c = 0; if (c >= 156) c = 155;
            if (!seen156[(size_t)c * 144 + sy]) { seen156[(size_t)c * 144 + sy] = 1; nz156++; }
            int c4 = c * 4 + predmod4[i];
            if (!seen624[(size_t)c4 * 144 + sy]) { seen624[(size_t)c4 * 144 + sy] = 1; nz624++; }
        }
        printf("table estimate: 156 ctx: 18*156=%d + nz=%zu = %zu bytes/block; 624 ctx: 18*624=%d + nz=%zu = %zu bytes/block\n",
               18 * 156, nz156, 18 * 156 + nz156, 18 * 624, nz624, 18 * 624 + nz624);
        printf("table overhead per block: %zu bytes; over 16 blocks: %zu bytes; ideal comb gain 0.0045 bits/sample = %.0f bytes\n",
               (18 * 624 + nz624) - (18 * 156 + nz156), 16 * ((18 * 624 + nz624) - (18 * 156 + nz156)),
               0.0045 * 69097518 / 8.0);
        free(seen156); free(seen624);
    }
    return 0;
}
