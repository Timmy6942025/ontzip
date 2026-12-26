// Context variants on best predictor (TM=352 RM=256 BETA=2) with vol/prev2/trend features.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n); if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = (size_t)n; return b;
}
typedef struct { int16_t *s; uint32_t n; } Read;
static const uint64_t GAINS[64] = {
25769839492,51539635487,85899371113,120259108422,154618846371,188978584576,219043355589,253403093941,283467865014,313532636094,343597407177,377957145557,403726949345,433791720430,463856491514,493921262598,523986033682,549755837470,579820608554,605590412342,635655183425,661424987212,687194791000,712964594787,738734398574,764504202360,790274006147,816043809933,837518646423,863288450210,884763286699,910533090485,932007926975,953482763464,974957599953,996432436442,1017907272931,1039382109420,1060856945908,1078036815100,1099511651588,1116691520780,1133871389972,1155346226460,1172526095651,1189705964842,1206885834033,1219770735928,1236950605119,1254130474309,1267015376204,1284195245394,1297080147288,1309965049182,1322849951076,1340029820265,1352914722159,1361504656756,1374389558649,1387274460542,1400159362435,1408749297032,1421634198924,1430224133521};
static const uint8_t LV_TAB[64] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1,1,1, 2,2,2,2,2,2, 3,3,3,3,3,3, 4,4,4,4,4,4,4,4,4,4, 5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5};
static const uint8_t LV8_TAB[64] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1, 2,2,2,2,2,2, 3,3,3,3,3,3, 4,4,4,4,4,4, 5,5,5,5,5,5, 6,6,6,6,6,6,6,6, 7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7};
static inline int sym168(int32_t ri, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= 3) { *eb = 0; *ev = 0; return a == 0 ? 0 : 1 + (a - 1) * 2 + neg; }
    else if (a < 28) { int d = a - 4; *eb = 1; *ev = d & 1; return 7 + (d >> 1) * 2 + neg; }
    else if (a < 60) { int d = a - 28; *eb = 2; *ev = d & 3; return 31 + (d >> 2) * 2 + neg; }
    else if (a < 124) { int d = a - 60; *eb = 3; *ev = d & 7; return 47 + (d >> 3) * 2 + neg; }
    else if (a < 252) { int d = a - 124; *eb = 4; *ev = d & 15; return 63 + (d >> 4) * 2 + neg; }
    else if (a < 508) { int d = a - 252; *eb = 5; *ev = d & 31; return 79 + (d >> 5) * 2 + neg; }
    else if (a < 1020) { int d = a - 508; *eb = 6; *ev = d & 63; return 95 + (d >> 6) * 2 + neg; }
    else if (a < 2044) { int d = a - 1020; *eb = 7; *ev = d & 127; return 111 + (d >> 7) * 2 + neg; }
    else if (a < 4092) { int d = a - 2044; *eb = 8; *ev = d & 255; return 127 + (d >> 8) * 2 + neg; }
    else { *eb = 32; *ev = (uint32_t)ri; return 143; }
}
static void read_sigma(const int16_t *s, uint32_t n, int *sq_out, int32_t *mean_out, int *std_out) {
    int64_t sum = 0, sum2 = 0; for (uint32_t i = 0; i < n; i++) { sum += s[i]; sum2 += (int64_t)s[i] * s[i]; }
    int64_t mean_i = n ? sum / (int64_t)n : 0;
    int32_t mean32 = (int32_t)(mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i);
    *mean_out = mean32;
    int64_t var = n ? sum2 / (int64_t)n - mean_i * mean_i : 0;
    if (var < 1) var = 1;
    int64_t sd = (int64_t)sqrt((double)var);
    while ((sd + 1) * (sd + 1) <= var) sd++;
    while (sd * sd > var) sd--;
    if (sd < 1) sd = 1; if (sd > 65535) sd = 65535;
    *std_out = (int)sd;
    uint32_t hist[1024]; memset(hist, 0, sizeof(hist)); uint32_t total_d2 = 0;
    if (n >= 3) {
        uint64_t span = n - 2; uint64_t step = span > 8192 ? span / 8192 : 1;
        for (uint64_t j = 2; j < n; j += step) {
            int32_t d2 = (int32_t)s[j] - 2*(int32_t)s[j-1] + (int32_t)s[j-2];
            int32_t a = d2 < 0 ? -d2 : d2; uint64_t b = a > 1023 ? 1023 : (uint64_t)a;
            hist[b]++; total_d2++;
        }
    }
    uint32_t med = 0;
    if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
    uint32_t sq0 = (med * 2421 + 500) / 1000;
    *sq_out = (int)(sq0 < 1 ? 1 : sq0 > 255 ? 255 : sq0);
}
static int agb9(int age) { if (age < 1) return 0; if (age < 2) return 1; if (age < 3) return 2; if (age < 4) return 3; if (age < 8) return 4; if (age < 16) return 5; if (age < 32) return 6; if (age < 64) return 7; return 8; }
static int agb12(int age) { if (age < 1) return 0; if (age < 2) return 1; if (age < 3) return 2; if (age < 4) return 3; if (age < 6) return 4; if (age < 8) return 5; if (age < 12) return 6; if (age < 16) return 7; if (age < 24) return 8; if (age < 32) return 9; if (age < 64) return 10; return 11; }
static int pab5(int32_t prev) { int a = prev < 0 ? -prev : prev; if (a < 6) return 0; if (a < 12) return 1; if (a < 24) return 2; if (a < 48) return 3; return 4; }
static int pab9(int32_t prev) { int a = prev < 0 ? -prev : prev; if (a < 3) return 0; if (a < 6) return 1; if (a < 9) return 2; if (a < 12) return 3; if (a < 18) return 4; if (a < 24) return 5; if (a < 36) return 6; if (a < 48) return 7; return 8; }
static int lvb6(int32_t level, int32_t mean, int32_t inv_std) {
    int32_t dn = (int32_t)(((int64_t)((level >> 8) - mean) * 16 * (int64_t)inv_std) >> 20);
    int32_t dc = dn < -32 ? -32 : dn > 31 ? 31 : dn;
    return LV_TAB[(dc + 32) & 63];
}
static int lvb8(int32_t level, int32_t mean, int32_t inv_std) {
    int32_t dn = (int32_t)(((int64_t)((level >> 8) - mean) * 16 * (int64_t)inv_std) >> 20);
    int32_t dc = dn < -32 ? -32 : dn > 31 ? 31 : dn;
    return LV8_TAB[(dc + 32) & 63];
}
static int lvb10(int32_t level, int32_t mean, int32_t inv_std) {
    int32_t dn = (int32_t)(((int64_t)((level >> 8) - mean) * 16 * (int64_t)inv_std) >> 20);
    if (dn < -32) return 0; if (dn < -16) return 1; if (dn < -8) return 2; if (dn < -3) return 3; if (dn < 0) return 4;
    if (dn < 3) return 5; if (dn < 8) return 6; if (dn < 16) return 7; if (dn < 32) return 8; return 9;
}
static int lvb12(int32_t level, int32_t mean, int32_t inv_std) {
    int32_t dn = (int32_t)(((int64_t)((level >> 8) - mean) * 16 * (int64_t)inv_std) >> 20);
    if (dn < -32) return 0; if (dn < -20) return 1; if (dn < -12) return 2; if (dn < -6) return 3; if (dn < -2) return 4; if (dn < 0) return 5;
    if (dn < 2) return 6; if (dn < 6) return 7; if (dn < 12) return 8; if (dn < 20) return 9; if (dn < 32) return 10; return 11;
}
static int volb2(int v) { return v < 48 ? 0 : 1; }
static int volb3(int v) { return v < 32 ? 0 : v < 56 ? 1 : 2; }
static int volb4(int v) { return v < 24 ? 0 : v < 40 ? 1 : v < 64 ? 2 : 3; }
static int volb5(int v) { return v < 20 ? 0 : v < 32 ? 1 : v < 48 ? 2 : v < 72 ? 3 : 4; }
static double H(uint32_t *cnt, int n) {
    double h = 0; uint64_t tot = 0; for (int i = 0; i < n; i++) tot += cnt[i];
    if (!tot) return 0;
    for (int i = 0; i < n; i++) if (cnt[i]) h += (double)cnt[i] * log2((double)tot / (double)cnt[i]);
    return h;
}
static uint64_t table_bytes(uint32_t *cnt, int nctx, int nsym) {
    uint64_t bytes = (nctx + 7) / 8;
    uint16_t *freq = malloc(sizeof(uint16_t) * nsym);
    for (int c = 0; c < nctx; c++) {
        uint32_t *row = cnt + (size_t)c * nsym;
        uint64_t total = 0; int nz = 0;
        for (int i = 0; i < nsym; i++) if (row[i]) { total += row[i]; nz++; }
        if (!total) continue;
        uint32_t f[256]; uint64_t rem[256]; uint64_t sum = 0;
        uint64_t R = 4096 - nz;
        for (int i = 0; i < nsym; i++) {
            if (row[i]) { uint64_t prod = (uint64_t)row[i] * R; uint64_t fl = prod / total; rem[i] = prod - fl * total; f[i] = (uint32_t)(1 + fl); sum += f[i]; }
            else { f[i] = 0; rem[i] = 0; }
        }
        uint64_t left = 4096 - sum;
        for (uint64_t k = 0; k < left; k++) {
            int best = -1; uint64_t bv = 0;
            for (int i = 0; i < nsym; i++) if (row[i] && rem[i] > bv) { bv = rem[i]; best = i; }
            if (best < 0) break;
            f[best]++; rem[best] = 0;
        }
        for (int i = 0; i < nsym; i++) freq[i] = (uint16_t)f[i];
        bytes += (nsym + 7) / 8;
        for (int i = 0; i < nsym; i++) if (freq[i]) bytes += (freq[i] >= 255 ? 3 : 1);
    }
    free(freq);
    return bytes;
}
int main(int argc, char **argv) {
    int variant = argc > 1 ? atoi(argv[1]) : 0;
    int TH1 = argc > 2 ? atoi(argv[2]) : 54;
    int TH2 = argc > 3 ? atoi(argv[3]) : 60;
    const char *path = argc > 4 ? argv[4] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    Read *reads = malloc(sizeof(Read) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16 + 34;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        reads[r].s = (int16_t *)(buf + pos); reads[r].n = ns; pos += (size_t)ns * 2; total += ns;
    }
    int nctx;
    switch (variant) {
        case 0: nctx = 1080; break;
        case 1: nctx = 1296; break;
        case 2: nctx = 1512; break;
        case 3: nctx = 1728; break;
        case 4: nctx = 1944; break;
        case 5: nctx = 540; break;
        case 6: nctx = 540; break;
        case 7: nctx = 1440; break;
        case 8: nctx = 2160; break;
        case 9: nctx = 1440; break;
        case 10: nctx = 1080; break;
        case 11: nctx = 2160; break;
        case 12: nctx = 1440; break;
        case 13: nctx = 1728; break;
        case 14: nctx = 2016; break;
        case 15: nctx = 2160; break;
        case 16: nctx = 2592; break;
        case 17: nctx = 1440; break;
        case 18: nctx = 1728; break;
        case 19: nctx = 1080; break;
        case 20: nctx = 2160; break;
        case 21: nctx = 1080; break;
        case 22: nctx = 1620; break;
        case 23: nctx = 720; break;
        case 24: nctx = 648; break;
        case 25: nctx = 756; break;
        case 26: nctx = 720; break;
        case 27: nctx = 1080; break;
        case 28: nctx = 1440; break;
        case 29: nctx = 1296; break;
        case 30: nctx = 864; break;
        case 31: nctx = 1620; break;
        case 32: nctx = 1440; break;
        case 33: nctx = 2160; break;
        case 34: nctx = 1296; break;
        case 35: nctx = 1728; break;
        case 36: nctx = 1440; break;
        case 37: nctx = 960; break;
        case 38: nctx = 1080; break;
        case 39: nctx = 1080; break;
        case 40: nctx = 2160; break;
        case 41: nctx = 1944; break;
        case 42: nctx = 3240; break;
        case 43: nctx = 864; break;
        case 44: nctx = 1440; break;
        case 45: nctx = 1080; break;
        case 46: nctx = 2160; break;
        case 47: nctx = 1620; break;
        case 48: nctx = 1620; break;
        case 49: nctx = 900; break;
        case 50: nctx = 1080; break;
        case 51: nctx = 2592; break;
        case 52: nctx = 1440; break;
        case 53: nctx = 2880; break;
        case 54: nctx = 3240; break;
        case 55: nctx = 2160; break;
        case 56: nctx = 4320; break;
        case 58: nctx = 1620; break;
        case 59: nctx = 1620; break;
        case 60: nctx = 2160; break;
        default:
            if (variant >= 100) {
                int m = variant - 100;
                if (m == 0) nctx = 1080;       // sig2
                else if (m == 1) nctx = 1620;  // sig3
                else if (m == 2) nctx = 1440;  // lvb8 + sig2
                else if (m == 3) nctx = 2160;  // lvb8 + sig3
                else if (m == 4) nctx = 2160;  // sig4
                else if (m == 5) nctx = 2880;  // lvb8 + sig4
                else nctx = 1080;
            } else nctx = 1080;
            break;
    }
    uint32_t *cnt = calloc((size_t)nctx * 144, sizeof(uint32_t));
    uint64_t extra_bits = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        if (n == 0) continue;
        int sq, stdq; int32_t mean;
        read_sigma(s, n, &sq, &mean, &stdq);
        int inv_std = (1 << 20) / stdq;
        int TM = 352, RM = 256, BETA = 2, RST = 32;
        int t0 = (sq * 99 + 80) / 160; int T = (t0 * TM + 128) >> 8;
        int r0 = (sq * 3 + 5) / 10; int r1 = (r0 * RM + 128) >> 8; int ramp = r1 < 1 ? 1 : r1;
        int inv_ramp = 32768 / ramp;
        int km0 = 256 + BETA * (sq - 48); int km = km0 < 128 ? 128 : km0 > 512 ? 512 : km0;
        int32_t level = (int32_t)s[0] << 8, prev = 0, prev2 = 0, lastjump = 0, stepsign = 1;
        int32_t prev_level = level;
        int age = 0, vol_q = 0;
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = (((x << 8) - level) + 128) >> 8;
            int lvb = lvb6(level, mean, inv_std);
            int agb = agb9(age);
            int pab = pab5(prev);
            int ps = stepsign < 0 ? 1 : 0;
            int pv = prev < 0 ? 1 : 0;
            int pv2 = prev2 < 0 ? 1 : 0;
            int lj = (lastjump >= 48 || lastjump <= -48) ? 1 : 0;
            int trend = level > prev_level ? 1 : 0;
            int sig3 = sq < 40 ? 0 : sq < 56 ? 1 : 2;
            int base = ((agb * 6 + lvb) * 5 + pab) * 2 + ps;
            int c = 0;
            int pab6 = (prev >= 0 ? prev : -prev) < 6 ? 0 : (prev >= 0 ? prev : -prev) < 12 ? 1 : (prev >= 0 ? prev : -prev) < 24 ? 2 : (prev >= 0 ? prev : -prev) < 36 ? 3 : (prev >= 0 ? prev : -prev) < 48 ? 4 : 5;
            int pab7 = (prev >= 0 ? prev : -prev) < 6 ? 0 : (prev >= 0 ? prev : -prev) < 12 ? 1 : (prev >= 0 ? prev : -prev) < 18 ? 2 : (prev >= 0 ? prev : -prev) < 24 ? 3 : (prev >= 0 ? prev : -prev) < 36 ? 4 : (prev >= 0 ? prev : -prev) < 48 ? 5 : 6;
            int pab8 = (prev >= 0 ? prev : -prev) < 4 ? 0 : (prev >= 0 ? prev : -prev) < 8 ? 1 : (prev >= 0 ? prev : -prev) < 12 ? 2 : (prev >= 0 ? prev : -prev) < 18 ? 3 : (prev >= 0 ? prev : -prev) < 24 ? 4 : (prev >= 0 ? prev : -prev) < 36 ? 5 : (prev >= 0 ? prev : -prev) < 48 ? 6 : 7;
            int pab9 = (prev >= 0 ? prev : -prev) < 3 ? 0 : (prev >= 0 ? prev : -prev) < 6 ? 1 : (prev >= 0 ? prev : -prev) < 9 ? 2 : (prev >= 0 ? prev : -prev) < 12 ? 3 : (prev >= 0 ? prev : -prev) < 18 ? 4 : (prev >= 0 ? prev : -prev) < 24 ? 5 : (prev >= 0 ? prev : -prev) < 36 ? 6 : (prev >= 0 ? prev : -prev) < 48 ? 7 : 8;
            switch (variant) {
                case 0: c = base * 2 + pv; break;
                case 1: c = (((agb * 6 + lvb) * 6 + pab6) * 2 + ps) * 2 + pv; break;
                case 2: c = (((agb * 6 + lvb) * 7 + pab7) * 2 + ps) * 2 + pv; break;
                case 3: c = (((agb * 6 + lvb) * 8 + pab8) * 2 + ps) * 2 + pv; break;
                case 4: c = (((agb * 6 + lvb) * 9 + pab9) * 2 + ps) * 2 + pv; break;
                case 5: c = ((agb * 6 + lvb) * 5 + pab) * 2 + pv; break;
                case 6: c = ((agb * 6 + lvb) * 5 + pab) * 2 + ps; break;
                case 7: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + ps) * 2 + pv; break;
                case 8: c = (base * 2 + pv) * 2 + volb2(vol_q); break;
                case 9: c = (((agb12(age) * 6 + lvb) * 5 + pab) * 2 + ps) * 2 + pv; break;
                case 10: c = base * 2 + pv; break;
                case 11: c = (base * 2 + pv) * 2 + pv2; break;
                case 12: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + ps) * 2 + pv; break;
                case 13: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 6 + pab6) * 2 + ps) * 2 + pv; break;
                case 14: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 7 + pab7) * 2 + ps) * 2 + pv; break;
                case 15: c = (base * 2 + pv) * 2 + volb2(vol_q); break;
                case 16: c = ((((agb * 6 + lvb) * 6 + pab6) * 2 + ps) * 2 + pv) * 2 + volb2(vol_q); break;
                case 17: c = (((agb12(age) * 6 + lvb) * 5 + pab) * 2 + ps) * 2 + pv; break;
                case 18: c = (((agb12(age) * 6 + lvb) * 6 + pab6) * 2 + ps) * 2 + pv; break;
                case 19: c = base * 2 + pv; break;
                case 20: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + ps) * 2 + pv; break;
                case 21: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + volb2(vol_q); break;
                case 22: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + volb3(vol_q); break;
                case 23: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv); break;
                case 24: c = (((agb * 6 + lvb) * 6 + pab6) * 2 + pv); break;
                case 25: c = (((agb * 6 + lvb) * 7 + pab7) * 2 + pv); break;
                case 26: c = (((agb12(age) * 6 + lvb) * 5 + pab) * 2 + pv); break;
                case 27: c = ((((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + pv2); break;
                case 28: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 2 + volb2(vol_q)); break;
                case 29: c = ((((agb * 6 + lvb) * 6 + pab6) * 2 + pv) * 2 + volb2(vol_q)); break;
                case 30: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 6 + pab6) * 2 + pv); break;
                case 31: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + sig3; break;
                case 32: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 2 + pv2); break;
                case 33: c = ((((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + pv2) * 2 + volb2(vol_q); break;
                case 34: c = ((((agb * 6 + lvb) * 6 + pab6) * 2 + pv) * 2 + volb2(vol_q)); break;
                case 35: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 6 + pab6) * 2 + pv) * 2 + volb2(vol_q)); break;
                case 36: c = ((((agb12(age) * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + volb2(vol_q)); break;
                case 37: c = (((agb12(age) * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv); break;
                case 38: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + trend; break;
                case 39: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + lj; break;
                case 40: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 3 + sig3); break;
                case 41: c = ((((agb * 6 + lvb) * 6 + pab6) * 2 + pv) * 3 + sig3); break;
                case 42: c = ((((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + volb2(vol_q)) * 3 + sig3; break;
                case 43: c = (((agb * 8 + lvb8(level, mean, inv_std)) * 6 + pab6) * 2 + pv); break;
                case 44: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 2 + volb2(vol_q)); break;
                case 45: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + (sq >= 48 ? 1 : 0); break;
                case 46: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 4 + (sq < 36 ? 0 : sq < 44 ? 1 : sq < 56 ? 2 : 3); break;
                case 47: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + (sq < 44 ? 0 : sq < 60 ? 1 : 2); break;
                case 48: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + (sq < 36 ? 0 : sq < 52 ? 1 : 2); break;
                case 49: c = (((agb * 10 + lvb10(level, mean, inv_std)) * 5 + pab) * 2 + pv); break;
                case 50: c = (((agb * 12 + lvb12(level, mean, inv_std)) * 5 + pab) * 2 + pv); break;
                case 51: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 6 + pab6) * 2 + pv) * 3 + sig3); break;
                case 52: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 2 + (sq >= 48 ? 1 : 0)); break;
                case 53: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 4 + (sq < 36 ? 0 : sq < 44 ? 1 : sq < 56 ? 2 : 3)); break;
                case 54: c = ((((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + sig3) * 2 + pv2; break;
                case 55: c = (((agb12(age) * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + sig3; break;
                case 56: c = (((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 2 + volb2(vol_q)) * 3 + sig3); break;
                case 58: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + (stdq < 40 ? 0 : stdq < 56 ? 1 : 2); break;
                case 59: c = (((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 3 + (sq < 38 ? 0 : sq < 54 ? 1 : 2); break;
                case 60: c = ((((agb * 8 + lvb8(level, mean, inv_std)) * 5 + pab) * 2 + pv) * 3 + (sq < 36 ? 0 : sq < 52 ? 1 : 2)); break;
                default:
                    if (variant >= 100) {
                        int m = variant - 100;
                        int s2 = sq < TH1 ? 0 : 1;
                        int s3 = sq < TH1 ? 0 : sq < TH2 ? 1 : 2;
                        int s4 = sq < TH1 ? 0 : sq < TH2 ? 1 : sq < (TH2 + 8) ? 2 : 3;
                        int lv = lvb8(level, mean, inv_std);
                        int b540 = ((agb * 6 + lvb) * 5 + pab) * 2 + pv;
                        int b720 = ((agb * 8 + lv) * 5 + pab) * 2 + pv;
                        if (m == 0) c = b540 * 2 + s2;
                        else if (m == 1) c = b540 * 3 + s3;
                        else if (m == 2) c = b720 * 2 + s2;
                        else if (m == 3) c = b720 * 3 + s3;
                        else if (m == 4) c = b540 * 4 + s4;
                        else if (m == 5) c = b720 * 4 + s4;
                        else c = b540;
                    } else c = base * 2 + pv;
                    break;
            }
            if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
            int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
            cnt[(size_t)c * 144 + sym]++;
            extra_bits += eb;
            int a = ri < 0 ? -ri : ri;
            int t_lo = T - ramp, t_hi = T + ramp;
            int w0 = ((a - t_lo) * inv_ramp) >> 8;
            int w1 = a <= t_lo ? 0 : w0;
            int w = a >= t_hi ? 256 : w1;
            int ag32 = age < 63 ? age : 63;
            uint64_t g = GAINS[ag32 & 63];
            int k0a = (int)(int32_t)(g & 4294967295u);
            int k0 = (int)(((int64_t)k0a * km) >> 8);
            int32_t lvl_u = level + (int32_t)(((int64_t)ri * k0) >> 8);
            prev_level = level;
            level = lvl_u + (int32_t)(((int64_t)w * ((x << 8) - lvl_u)) >> 8);
            int reset = w > RST;
            if (reset) { lastjump = ri; stepsign = ri < 0 ? -1 : 1; }
            age = reset ? 0 : age + 1;
            prev2 = prev; prev = reset ? ri : ri;
            vol_q = (vol_q * 9 + a * 4 + 5) / 10;
        }
    }
    double bits = 0, qbits = 0;
    uint16_t *freq = malloc(sizeof(uint16_t) * 144);
    for (int c = 0; c < nctx; c++) {
        uint32_t *row = cnt + (size_t)c * 144;
        uint64_t tot = 0; int nz = 0;
        for (int i = 0; i < 144; i++) if (row[i]) { tot += row[i]; nz++; }
        if (!tot) continue;
        for (int i = 0; i < 144; i++) if (row[i]) bits += (double)row[i] * log2((double)tot / (double)row[i]);
        uint32_t f[144]; uint64_t rem[144]; uint64_t sum = 0;
        uint64_t R = 4096 - nz;
        for (int i = 0; i < 144; i++) {
            if (row[i]) { uint64_t prod = (uint64_t)row[i] * R; uint64_t fl = prod / tot; rem[i] = prod - fl * tot; f[i] = (uint32_t)(1 + fl); sum += f[i]; }
            else { f[i] = 0; rem[i] = 0; }
        }
        uint64_t left = 4096 - sum;
        for (uint64_t k = 0; k < left; k++) {
            int best = -1; uint64_t bv = 0;
            for (int i = 0; i < 144; i++) if (row[i] && rem[i] > bv) { bv = rem[i]; best = i; }
            if (best < 0) break;
            f[best]++; rem[best] = 0;
        }
        for (int i = 0; i < 144; i++) { freq[i] = (uint16_t)f[i]; if (f[i]) qbits += (double)row[i] * log2(4096.0 / (double)f[i]); }
    }
    free(freq);
    uint64_t tb = table_bytes(cnt, nctx, 144);
    double total_bits = qbits + (double)extra_bits;
    double total_bytes = total_bits / 8.0 + (double)tb + 14900.0;
    printf("variant=%d nctx=%d exactH=%.4f qH=%.4f extra=%.4f table=%llu total=%.0f B (%.4f b/s)\n",
           variant, nctx, (bits + extra_bits) / (double)total, qbits / (double)total, (double)extra_bits / (double)total,
           (unsigned long long)tb, total_bytes, total_bytes * 8.0 / (double)total);
    return 0;
}
