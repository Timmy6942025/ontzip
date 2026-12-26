// Signal E: alphabet size vs context count tradeoff (entropy + extra bits + table overhead).
// Build: clang -O3 -fwrapv -o alphabet_test alphabet_test.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}
static const uint64_t GAINS[64] = {25769839492ULL, 51539635487ULL, 85899371113ULL, 120259108422ULL, 154618846371ULL, 188978584576ULL, 219043355589ULL, 253403093941ULL, 283467865014ULL, 313532636094ULL, 343597407177ULL, 377957145557ULL, 403726949345ULL, 433791720430ULL, 463856491514ULL, 493921262598ULL, 523986033682ULL, 549755837470ULL, 579820608554ULL, 605590412342ULL, 635655183425ULL, 661424987212ULL, 687194791000ULL, 712964594787ULL, 738734398574ULL, 764504202360ULL, 790274006147ULL, 816043809933ULL, 837518646423ULL, 863288450210ULL, 884763286699ULL, 910533090485ULL, 932007926975ULL, 953482763464ULL, 974957599953ULL, 996432436442ULL, 1017907272931ULL, 1039382109420ULL, 1060856945908ULL, 1078036815100ULL, 1099511651588ULL, 1116691520780ULL, 1133871389972ULL, 1155346226460ULL, 1172526095651ULL, 1189705964842ULL, 1206885834033ULL, 1219770735928ULL, 1236950605119ULL, 1254130474309ULL, 1267015376204ULL, 1284195245394ULL, 1297080147288ULL, 1309965049182ULL, 1322849951076ULL, 1340029820265ULL, 1352914722159ULL, 1361504656756ULL, 1374389558649ULL, 1387274460542ULL, 1400159362435ULL, 1408749297032ULL, 1421634198924ULL, 1430224133521ULL};
static const uint8_t CTX_TAB[320] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,15,15,15,15,20,20,20,20,20,20,20,20,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,35,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static inline int32_t ctx_of(uint32_t age, int32_t level, int32_t read_mean, int32_t prev) {
    int32_t d = (level >> 8) - read_mean;
    int32_t dc = d < -64 ? -64 : d > 63 ? 63 : d;
    uint64_t lv = CTX_TAB[(dc + 64) & 127];
    if (age <= 1) return (int32_t)(age * 6 + lv);
    else if (age <= 3) return (int32_t)(12 + (lv >> 1));
    else {
        uint32_t ag32 = age < 64 ? age : 64;
        int32_t a = prev < 0 ? -prev : prev;
        int32_t ac = a > 63 ? 63 : a;
        return (int32_t)(CTX_TAB[192 + (ag32 & 127)] + CTX_TAB[128 + (ac & 63)]);
    }
}
// alphabet schemes: map ri -> (sym, extra_bits, extra_val)
// scheme 0: sig-kalman 168 symbols
static inline void sym168(int32_t ri, int *sym, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= 3) { *sym = a == 0 ? 0 : 1 + (a - 1) * 2 + neg; *eb = 0; *ev = 0; }
    else if (a < 52) { int d = a - 4; *sym = 7 + (d >> 1) * 2 + neg; *eb = 1; *ev = d & 1; }
    else if (a < 84) { int d = a - 52; *sym = 55 + (d >> 2) * 2 + neg; *eb = 2; *ev = d & 3; }
    else if (a < 148) { int d = a - 84; *sym = 71 + (d >> 3) * 2 + neg; *eb = 3; *ev = d & 7; }
    else if (a < 276) { int d = a - 148; *sym = 87 + (d >> 4) * 2 + neg; *eb = 4; *ev = d & 15; }
    else if (a < 532) { int d = a - 276; *sym = 103 + (d >> 5) * 2 + neg; *eb = 5; *ev = d & 31; }
    else if (a < 1044) { int d = a - 532; *sym = 119 + (d >> 6) * 2 + neg; *eb = 6; *ev = d & 63; }
    else if (a < 2068) { int d = a - 1044; *sym = 135 + (d >> 7) * 2 + neg; *eb = 7; *ev = d & 127; }
    else if (a < 4116) { int d = a - 2068; *sym = 151 + (d >> 8) * 2 + neg; *eb = 8; *ev = d & 255; }
    else { *sym = 167; *eb = 32; *ev = (uint32_t)ri; }
}
// scheme 1: 80 symbols: exact 0..3 (7), then 4 buckets per octave, sign interleaved
// buckets: [4,5],[6,7],[8,11],[12,15],[16,23],[24,31],[32,47],[48,63],[64,95],[96,127],[128,191],[192,255],[256,383],[384,511],[512,767],[768,1023],[1024,1535],[1536,2047],[2048,3071],[3072,4095], escape
static const int B80_LO[20] = {4,6,8,12,16,24,32,48,64,96,128,192,256,384,512,768,1024,1536,2048,3072};
static const int B80_HI[20] = {5,7,11,15,23,31,47,63,95,127,191,255,383,511,767,1023,1535,2047,3071,4095};
static inline void sym80(int32_t ri, int *sym, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= 3) { *sym = a == 0 ? 0 : 1 + (a - 1) * 2 + neg; *eb = 0; *ev = 0; return; }
    for (int i = 0; i < 20; i++) if (a <= B80_HI[i]) {
        int w = B80_HI[i] - B80_LO[i] + 1; // power of 2
        int ebv = 0; while ((1 << ebv) < w) ebv++;
        *sym = 7 + i * 2 + neg; *eb = ebv; *ev = (uint32_t)(a - B80_LO[i]); return;
    }
    *sym = 47; *eb = 32; *ev = (uint32_t)ri;
}
// scheme 2: 48 symbols: exact 0..3 (7), 2 buckets per octave: [4,7],[8,15],[16,31],[32,63],[64,127],[128,255],[256,511],[512,1023],[1024,2047],[2048,4095], escape
static inline void sym48(int32_t ri, int *sym, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= 3) { *sym = a == 0 ? 0 : 1 + (a - 1) * 2 + neg; *eb = 0; *ev = 0; return; }
    int k = 0; int lo = 4;
    while (k < 10 && a >= lo * 2) { lo *= 2; k++; }
    if (k < 10) { *sym = 7 + k * 2 + neg; *eb = 2 + k; *ev = (uint32_t)(a - lo); return; }
    *sym = 27; *eb = 32; *ev = (uint32_t)ri;
}
#define MAXSYM 200
#define MAXCTX 1080
static uint32_t cnt[3][4][MAXCTX][MAXSYM]; static uint32_t tot[3][4][MAXCTX]; static double extrabits[3];
static double ent_scheme(int sc, int ci, int nctx, int nsym, size_t n) {
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[sc][ci][c]) {
        double hc = 0; int nz = 0;
        for (int s = 0; s < nsym; s++) if (cnt[sc][ci][c][s]) { double p = (double)cnt[sc][ci][c][s]/tot[sc][ci][c]; hc -= p*log2(p); nz++; }
        h += hc * tot[sc][ci][c] + (nz - 1) / (2.0 * log(2.0));
    }
    return h / n;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; }
    size_t n0 = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        if (n == 0) continue;
        int16_t s0 = s[0];
        int64_t sum = 0; for (uint32_t i = 0; i < n; i++) sum += s[i];
        int64_t mean_i = sum / (int64_t)n;
        int32_t mean32 = (int32_t)(mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i);
        static uint32_t hist[1024]; memset(hist, 0, sizeof(hist)); uint32_t total_d2 = 0;
        if (n >= 3) {
            uint64_t span = n - 2; uint64_t step = span > 8192 ? span / 8192 : 1;
            for (uint64_t j = 2; j < n; j += step) {
                int32_t d2 = (int32_t)s[j] - 2*(int32_t)s[j-1] + (int32_t)s[j-2];
                int32_t aa = d2 < 0 ? -d2 : d2; uint64_t b = aa > 1023 ? 1023 : (uint64_t)aa;
                hist[b]++; total_d2++;
            }
        }
        uint32_t med = 0;
        if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
        uint32_t sq0 = (med * 2421 + 500) / 1000;
        uint32_t sq = sq0 < 1 ? 1 : sq0 > 255 ? 255 : sq0;
        int32_t sq32 = (int32_t)sq;
        int32_t T = (sq32 * 99 + 80) / 160;
        int32_t ramp0 = (sq32 * 3 + 5) / 10;
        int32_t ramp = ramp0 < 1 ? 1 : ramp0;
        int32_t inv_ramp = 32768 / ramp;
        int32_t t_lo = T - ramp, t_hi = T + ramp;
        int32_t level = (int32_t)s0 << 8, slope = 0, prev = 0;
        uint32_t age = 0;
        for (uint32_t k = 1; k < n; k++) {
            int32_t x = s[k];
            int32_t ctx40 = ctx_of(age, level, mean32, prev);
            int32_t pred = level + slope;
            int32_t rr = (x << 8) - pred;
            int32_t ri = (rr + 128) >> 8;
            int32_t aa = ri < 0 ? -ri : ri;
            int32_t d = (level >> 8) - mean32;
            int32_t dc = d < -64 ? -64 : d > 63 ? 63 : d;
            int lvb = CTX_TAB[(dc + 64) & 127];
            int agb = age < 1 ? 0 : age < 2 ? 1 : age < 3 ? 2 : age < 4 ? 3 : age < 8 ? 4 : age < 16 ? 5 : age < 32 ? 6 : age < 64 ? 7 : 8;
            int prevab = prev < 0 ? -prev : prev;
            int pab = prevab < 6 ? 0 : prevab < 12 ? 1 : prevab < 24 ? 2 : prevab < 48 ? 3 : 4;
            int ps = prev < 0 ? 1 : 0;
            int ctx540 = ((agb * 6 + lvb) * 5 + pab) * 2 + ps;
            int ctx270 = (agb * 6 + lvb) * 5 + pab;
            int ctx1080 = ctx540 * 2 + (sq >= 45 ? 1 : 0);
            int ctxs[4] = {ctx40, ctx270, ctx540, ctx1080};
            int sym, eb; uint32_t ev;
            sym168(ri, &sym, &eb, &ev);
            for (int c = 0; c < 4; c++) { cnt[0][c][ctxs[c]][sym]++; tot[0][c][ctxs[c]]++; }
            extrabits[0] += eb;
            sym80(ri, &sym, &eb, &ev);
            for (int c = 0; c < 4; c++) { cnt[1][c][ctxs[c]][sym]++; tot[1][c][ctxs[c]]++; }
            extrabits[1] += eb;
            sym48(ri, &sym, &eb, &ev);
            for (int c = 0; c < 4; c++) { cnt[2][c][ctxs[c]][sym]++; tot[2][c][ctxs[c]]++; }
            extrabits[2] += eb;
            n0++;
            int32_t w0 = ((aa - t_lo) * inv_ramp) >> 8;
            int32_t w1 = aa <= t_lo ? 0 : w0;
            int32_t w = aa >= t_hi ? 256 : w1;
            uint32_t ag32 = age < 63 ? age : 63;
            uint64_t g = GAINS[ag32 & 63];
            int32_t k0 = (int32_t)(g & 4294967295ULL);
            int32_t k1 = (int32_t)(g >> 32);
            int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
            int32_t slp_u = slope + (int32_t)(((int64_t)ri * (int64_t)k1) >> 8);
            level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
            slope = slp_u - (int32_t)(((int64_t)w * (int64_t)slp_u) >> 8);
            int reset = w > 128;
            age = reset ? 0 : age + 1;
            prev = reset ? 0 : ri;
        }
    }
    int nctxs[4] = {40, 270, 540, 1080};
    int nsyms[3] = {168, 48, 28};
    for (int sc = 0; sc < 3; sc++) {
        for (int ci = 0; ci < 4; ci++) {
            double h = ent_scheme(sc, ci, nctxs[ci], nsyms[sc], n0);
            double table_bits = (double)nctxs[ci] * nsyms[sc] * 2.0 * 8.0 / n0;
            printf("scheme=%s nctx=%4d Hsym=%.4f Eeb=%.4f total=%.4f\n",
                sc == 0 ? "168sym" : sc == 1 ? "48sym" : "28sym", nctxs[ci], h, extrabits[sc]/n0, h + extrabits[sc]/n0 + table_bits);
        }
    }
    return 0;
}
