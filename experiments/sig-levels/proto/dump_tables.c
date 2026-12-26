// Dump normalized frequency tables for 540 contexts x 168 symbols to /tmp/tables540.bin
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
static inline int sym168(int32_t ri, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= 3) { *eb = 0; *ev = 0; return a == 0 ? 0 : 1 + (a - 1) * 2 + neg; }
    else if (a < 52) { int d = a - 4; *eb = 1; *ev = d & 1; return 7 + (d >> 1) * 2 + neg; }
    else if (a < 84) { int d = a - 52; *eb = 2; *ev = d & 3; return 55 + (d >> 2) * 2 + neg; }
    else if (a < 148) { int d = a - 84; *eb = 3; *ev = d & 7; return 71 + (d >> 3) * 2 + neg; }
    else if (a < 276) { int d = a - 148; *eb = 4; *ev = d & 15; return 87 + (d >> 4) * 2 + neg; }
    else if (a < 532) { int d = a - 276; *eb = 5; *ev = d & 31; return 103 + (d >> 5) * 2 + neg; }
    else if (a < 1044) { int d = a - 532; *eb = 6; *ev = d & 63; return 119 + (d >> 6) * 2 + neg; }
    else if (a < 2068) { int d = a - 1044; *eb = 7; *ev = d & 127; return 135 + (d >> 7) * 2 + neg; }
    else if (a < 4116) { int d = a - 2068; *eb = 8; *ev = d & 255; return 151 + (d >> 8) * 2 + neg; }
    else { *eb = 32; *ev = (uint32_t)ri; return 167; }
}
#define NSYM 168
#define NCTX 540
static uint32_t cnt[NCTX][NSYM];
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; }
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
            int ctx = ((agb * 6 + lvb) * 5 + pab) * 2 + ps;
            int eb; uint32_t ev;
            int sym = sym168(ri, &eb, &ev);
            cnt[ctx][sym]++;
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
    FILE *fc = fopen("/tmp/counts540.bin", "wb");
    fwrite(cnt, sizeof(uint32_t), NCTX * NSYM, fc);
    fclose(fc);
    // normalize to 4096 like sig-kalman
    FILE *f = fopen("/tmp/tables540.bin", "wb");
    for (int c = 0; c < NCTX; c++) {
        uint64_t total = 0; int nz = 0;
        for (int s = 0; s < NSYM; s++) if (cnt[c][s]) { total += cnt[c][s]; nz++; }
        uint16_t freq[NSYM]; memset(freq, 0, sizeof(freq));
        if (total > 0) {
            uint64_t R = 4096 - nz;
            uint64_t rem[NSYM]; uint64_t sum = 0;
            for (int s = 0; s < NSYM; s++) if (cnt[c][s]) {
                uint64_t prod = (uint64_t)cnt[c][s] * R;
                uint64_t fl = prod / total; rem[s] = prod - fl * total;
                freq[s] = (uint16_t)(1 + fl); sum += freq[s];
            } else rem[s] = 0;
            uint64_t left = 4096 - sum;
            for (uint64_t k = 0; k < left; k++) {
                int best = -1; uint64_t bv = 0;
                for (int s = 0; s < NSYM; s++) if (cnt[c][s] && rem[s] > bv) { bv = rem[s]; best = s; }
                if (best < 0) break;
                freq[best]++; rem[best] = 0;
            }
        }
        fwrite(freq, sizeof(uint16_t), NSYM, f);
    }
    fclose(f);
    printf("wrote /tmp/tables540.bin\n");
    return 0;
}
