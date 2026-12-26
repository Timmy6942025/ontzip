// Extra-bits conditional entropy analysis on best config.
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
#define NC 1080
#define NS 144
#define NE 256
static double H(uint32_t *cnt, int n) {
    double h = 0; uint64_t tot = 0; for (int i = 0; i < n; i++) tot += cnt[i];
    if (!tot) return 0;
    for (int i = 0; i < n; i++) if (cnt[i]) h += (double)cnt[i] * log2((double)tot / (double)cnt[i]);
    return h;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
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
    // counts[cond][sym][ev]
    uint32_t *c_sym = calloc((size_t)NS * NE, sizeof(uint32_t));
    uint32_t *c_lvb = calloc((size_t)6 * NS * NE, sizeof(uint32_t));
    uint32_t *c_age = calloc((size_t)9 * NS * NE, sizeof(uint32_t));
    uint32_t *c_pab = calloc((size_t)5 * NS * NE, sizeof(uint32_t));
    uint32_t *c_pv = calloc((size_t)2 * NS * NE, sizeof(uint32_t));
    uint32_t *c_sig = calloc((size_t)2 * NS * NE, sizeof(uint32_t));
    uint32_t *c_ctx = calloc((size_t)NC * NS * NE, sizeof(uint32_t));
    uint32_t *c_lvb_age = calloc((size_t)54 * NS * NE, sizeof(uint32_t));
    uint32_t *c_lvb_pab = calloc((size_t)30 * NS * NE, sizeof(uint32_t));
    uint32_t *c_lvb_pv = calloc((size_t)12 * NS * NE, sizeof(uint32_t));
    uint32_t *c_lvb_sig = calloc((size_t)12 * NS * NE, sizeof(uint32_t));
    uint32_t *c_age_pv = calloc((size_t)18 * NS * NE, sizeof(uint32_t));
    uint32_t *c_lvb_age_pv = calloc((size_t)108 * NS * NE, sizeof(uint32_t));
    uint32_t *c_symcnt = calloc((size_t)NC * NS, sizeof(uint32_t));
    uint64_t raw_extra = 0;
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
        int32_t level = (int32_t)s[0] << 8, prev = 0, stepsign = 1;
        int age = 0;
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = (((x << 8) - level) + 128) >> 8;
            int lvb = lvb6(level, mean, inv_std);
            int agb = agb9(age);
            int pab = pab5(prev);
            int pv = prev < 0 ? 1 : 0;
            int s2 = sq < 54 ? 0 : 1;
            int c = ((((agb * 6 + lvb) * 5 + pab) * 2 + pv) * 2 + s2);
            if (c < 0) c = 0; if (c >= NC) c = NC - 1;
            int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
            c_symcnt[(size_t)c * NS + sym]++;
            if (eb > 0 && eb <= 8) {
                raw_extra += eb;
                c_sym[(size_t)sym * NE + ev]++;
                c_lvb[((size_t)lvb * NS + sym) * NE + ev]++;
                c_age[((size_t)agb * NS + sym) * NE + ev]++;
                c_pab[((size_t)pab * NS + sym) * NE + ev]++;
                c_pv[((size_t)pv * NS + sym) * NE + ev]++;
                c_sig[((size_t)s2 * NS + sym) * NE + ev]++;
                c_ctx[((size_t)c * NS + sym) * NE + ev]++;
                c_lvb_age[(((size_t)lvb * 9 + agb) * NS + sym) * NE + ev]++;
                c_lvb_pab[(((size_t)lvb * 5 + pab) * NS + sym) * NE + ev]++;
                c_lvb_pv[(((size_t)lvb * 2 + pv) * NS + sym) * NE + ev]++;
                c_lvb_sig[(((size_t)lvb * 2 + s2) * NS + sym) * NE + ev]++;
                c_age_pv[(((size_t)agb * 2 + pv) * NS + sym) * NE + ev]++;
                c_lvb_age_pv[((((size_t)lvb * 9 + agb) * 2 + pv) * NS + sym) * NE + ev]++;
            }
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
            level = lvl_u + (int32_t)(((int64_t)w * ((x << 8) - lvl_u)) >> 8);
            int reset = w > RST;
            if (reset) { stepsign = ri < 0 ? -1 : 1; }
            age = reset ? 0 : age + 1;
            prev = ri;
        }
    }
    double N = (double)total;
    double hsym = 0;
    for (int c = 0; c < NC; c++) hsym += H(c_symcnt + (size_t)c * NS, NS);
    double h_sym = 0, h_lvb = 0, h_age = 0, h_pab = 0, h_pv = 0, h_sig = 0, h_ctx = 0, h_lvb_age = 0, h_lvb_pab = 0, h_lvb_pv = 0, h_lvb_sig = 0, h_age_pv = 0, h_lvb_age_pv = 0;
    for (int s = 0; s < NS; s++) h_sym += H(c_sym + (size_t)s * NE, NE);
    for (int k = 0; k < 6; k++) for (int s = 0; s < NS; s++) h_lvb += H(c_lvb + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 9; k++) for (int s = 0; s < NS; s++) h_age += H(c_age + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 5; k++) for (int s = 0; s < NS; s++) h_pab += H(c_pab + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 2; k++) for (int s = 0; s < NS; s++) h_pv += H(c_pv + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 2; k++) for (int s = 0; s < NS; s++) h_sig += H(c_sig + ((size_t)k * NS + s) * NE, NE);
    for (int c = 0; c < NC; c++) for (int s = 0; s < NS; s++) h_ctx += H(c_ctx + ((size_t)c * NS + s) * NE, NE);
    for (int k = 0; k < 54; k++) for (int s = 0; s < NS; s++) h_lvb_age += H(c_lvb_age + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 30; k++) for (int s = 0; s < NS; s++) h_lvb_pab += H(c_lvb_pab + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 12; k++) for (int s = 0; s < NS; s++) h_lvb_pv += H(c_lvb_pv + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 12; k++) for (int s = 0; s < NS; s++) h_lvb_sig += H(c_lvb_sig + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 18; k++) for (int s = 0; s < NS; s++) h_age_pv += H(c_age_pv + ((size_t)k * NS + s) * NE, NE);
    for (int k = 0; k < 108; k++) for (int s = 0; s < NS; s++) h_lvb_age_pv += H(c_lvb_age_pv + ((size_t)k * NS + s) * NE, NE);
    printf("H(sym|ctx)=%.4f raw_extra=%.4f exactH=%.4f\n", hsym / N, (double)raw_extra / N, (hsym + h_ctx) / N);
    printf("H(ev|sym)=%.4f  |lvb=%.4f  |age=%.4f  |pab=%.4f  |pv=%.4f  |sig=%.4f  |ctx=%.4f\n",
           h_sym / N, h_lvb / N, h_age / N, h_pab / N, h_pv / N, h_sig / N, h_ctx / N);
    printf("H(ev|sym,lvb,age)=%.4f  |lvb,pab=%.4f  |lvb,pv=%.4f  |lvb,sig=%.4f  |age,pv=%.4f  |lvb,age,pv=%.4f\n",
           h_lvb_age / N, h_lvb_pab / N, h_lvb_pv / N, h_lvb_sig / N, h_age_pv / N, h_lvb_age_pv / N);
    return 0;
}
