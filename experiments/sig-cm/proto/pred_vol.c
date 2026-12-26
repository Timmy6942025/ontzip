// Predictor sweep: H0 and E1080 static total for parameterized predictor.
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
static int pab5(int32_t prev) { int a = prev < 0 ? -prev : prev; if (a < 6) return 0; if (a < 12) return 1; if (a < 24) return 2; if (a < 48) return 3; return 4; }
static int lvb6(int32_t level, int32_t mean, int32_t inv_std) {
    int32_t dn = (int32_t)(((int64_t)((level >> 8) - mean) * 16 * (int64_t)inv_std) >> 20);
    int32_t dc = dn < -32 ? -32 : dn > 31 ? 31 : dn;
    return LV_TAB[(dc + 32) & 63];
}
int main(int argc, char **argv) {
    // args: mode TM RM BETA K1M GAMMA K1KMULT(0/1)
    int mode = argc > 1 ? atoi(argv[1]) : 0;
    int TM = argc > 2 ? atoi(argv[2]) : 288;
    int RM = argc > 3 ? atoi(argv[3]) : 320;
    int BETA = argc > 4 ? atoi(argv[4]) : 4;
    int K1M = argc > 5 ? atoi(argv[5]) : 0;
    int GAMMA = argc > 6 ? atoi(argv[6]) : 0;
    int K1KM = argc > 7 ? atoi(argv[7]) : 0;
    int RST = argc > 8 ? atoi(argv[8]) : 128;
    int K0M = argc > 9 ? atoi(argv[9]) : 256;
    int WRESET = argc > 10 ? atoi(argv[10]) : 0;
    int PREVRST = argc > 11 ? atoi(argv[11]) : 0;
    int K0RST = argc > 12 ? atoi(argv[12]) : 256;
    int VT = argc > 13 ? atoi(argv[13]) : 0;
    int VR = argc > 14 ? atoi(argv[14]) : 0;
    int KV = argc > 15 ? atoi(argv[15]) : 0;
    const char *path = argc > 16 ? argv[16] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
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
    int nctx = 1080;
    uint32_t *cnt = calloc((size_t)nctx * 144, sizeof(uint32_t));
    uint64_t extra_bits = 0;
    uint32_t *h0 = calloc(65536, sizeof(uint32_t));
    uint64_t h0_n = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        if (n == 0) continue;
        int sq, stdq; int32_t mean;
        read_sigma(s, n, &sq, &mean, &stdq);
        int inv_std = (1 << 20) / stdq;
        int t0 = (sq * 99 + 80) / 160; int T = (t0 * TM + 128) >> 8;
        int r0 = (sq * 3 + 5) / 10; int r1 = (r0 * RM + 128) >> 8; int ramp = r1 < 1 ? 1 : r1;
        int inv_ramp = 32768 / ramp;
        int km0 = 256 + BETA * (sq - 48); int km = km0 < 128 ? 128 : km0 > 512 ? 512 : km0;
        int32_t level = (int32_t)s[0] << 8, slope = 0, prev = 0, stepsign = 1;
        int age = 0, vol_q = 0;
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t pred = level + slope;
            int32_t ri = (((x << 8) - pred) + 128) >> 8;
            int lvb = lvb6(level, mean, inv_std);
            int agb = agb9(age);
            int pab = pab5(prev);
            int ps = stepsign < 0 ? 1 : 0;
            int pv = prev < 0 ? 1 : 0;
            int c = (((agb * 6 + lvb) * 5 + pab) * 2 + ps) * 2 + pv;
            if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
            int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
            cnt[(size_t)c * 144 + sym]++;
            extra_bits += eb;
            h0[(ri + 32768) & 65535]++; h0_n++;
            int a = ri < 0 ? -ri : ri;
            int af = age == 0 ? 2 : age == 1 ? 1 : age < 4 ? 0 : age < 8 ? -1 : -2;
            int Teff = (T * (256 + GAMMA * af) + 128) >> 8; if (Teff < 1) Teff = 1;
            if (VT) Teff += ((vol_q - 48) * VT) >> 8;
            int ramp_eff = ramp;
            if (VR) { ramp_eff += ((vol_q - 48) * VR) >> 8; if (ramp_eff < 1) ramp_eff = 1; }
            int inv_ramp_eff = VR ? 32768 / ramp_eff : inv_ramp;
            int t_lo = Teff - ramp_eff, t_hi = Teff + ramp_eff;
            int w0 = ((a - t_lo) * inv_ramp_eff) >> 8;
            int w1 = a <= t_lo ? 0 : w0;
            int w = a >= t_hi ? 256 : w1;
            int ag32 = age < 63 ? age : 63;
            uint64_t g = GAINS[ag32 & 63];
            int k0a = (int)(int32_t)(g & 4294967295u);
            int k1a = (int)(int32_t)(g >> 32);
            int k0 = (int)(((int64_t)k0a * km) >> 8);
            k0 = (int)(((int64_t)k0 * K0M) >> 8);
            if (KV) { int kv = 256 + (((vol_q - 48) * KV) >> 8); if (kv < 64) kv = 64; if (kv > 512) kv = 512; k0 = (int)(((int64_t)k0 * kv) >> 8); }
            int k1 = (int)(((int64_t)k1a * K1M) >> 8);
            if (K1KM) k1 = (int)(((int64_t)k1 * km) >> 8);
            int reset = w > RST;
            if (reset) k0 = (int)(((int64_t)k0 * K0RST) >> 8);
            int32_t lvl_u = pred + (int32_t)(((int64_t)ri * k0) >> 8);
            int32_t slp_u = slope + (int32_t)(((int64_t)ri * k1) >> 8);
            int wuse = w;
            if (reset && WRESET == 1) wuse = 256;
            else if (reset && WRESET == 2) wuse = 192;
            else if (reset && WRESET == 3) wuse = 128;
            level = lvl_u + (int32_t)(((int64_t)wuse * ((x << 8) - lvl_u)) >> 8);
            slope = slp_u - (int32_t)(((int64_t)wuse * slp_u) >> 8);
            if (reset) { stepsign = ri < 0 ? -1 : 1; }
            age = reset ? 0 : age + 1;
            prev = reset ? (PREVRST ? ri : 0) : ri;
            vol_q = (vol_q * 9 + a * 4 + 5) / 10;
        }
    }
    double h0bits = 0.0;
    for (int i = 0; i < 65536; i++) if (h0[i]) h0bits += (double)h0[i] * log2((double)h0_n / (double)h0[i]);
    double bits = 0.0, qbits = 0.0;
    uint64_t tbytes = (nctx + 7) / 8;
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
        tbytes += 18;
        for (int i = 0; i < 144; i++) if (freq[i]) tbytes += (freq[i] >= 255 ? 3 : 1);
    }
    free(freq);
    double total_bits = qbits + (double)extra_bits;
    double total_bytes = total_bits / 8.0 + (double)tbytes + 14900.0;
    printf("mode=%d TM=%d RM=%d BETA=%d K1M=%d GAMMA=%d K1KM=%d RST=%d K0M=%d WR=%d PR=%d KR=%d VT=%d VR=%d KV=%d H0=%.4f exactH=%.4f qH=%.4f extra=%.4f table=%llu total=%.0f B (%.4f b/s)\n",
           mode, TM, RM, BETA, K1M, GAMMA, K1KM, RST, K0M, WRESET, PREVRST, K0RST, VT, VR, KV, h0bits / (double)h0_n, bits / (double)total, qbits / (double)total, (double)extra_bits / (double)total,
           (unsigned long long)tbytes, total_bytes, total_bytes * 8.0 / (double)total);
    return 0;
}
