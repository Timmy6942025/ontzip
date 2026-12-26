// Static high-bit tree + low-bit conditional entropy/table cost for k=4..7.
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
    // For k=4..7: h counts [NC][1<<k], low counts [NC][1<<k][1<<k] (for exact), global low [1<<k][1<<k], low by age [9][1<<k][1<<k], low by lvb [6][1<<k][1<<k], low by pab [5], low by prevsign [2], low by stepsign [2]
    int ks[4] = {4, 5, 6, 7};
    for (int ki = 0; ki < 4; ki++) {
        int k = ks[ki]; int NS = 1 << k; int NL = 1 << k;
        uint32_t *hc = calloc((size_t)NC * NS, sizeof(uint32_t));
        uint32_t *lc = calloc((size_t)NC * NS * NL, sizeof(uint32_t));
        uint32_t *lg = calloc((size_t)NS * NL, sizeof(uint32_t));
        uint32_t *la = calloc((size_t)9 * NS * NL, sizeof(uint32_t));
        uint32_t *ll = calloc((size_t)6 * NS * NL, sizeof(uint32_t));
        uint32_t *lp = calloc((size_t)5 * NS * NL, sizeof(uint32_t));
        uint32_t *lv = calloc((size_t)2 * NS * NL, sizeof(uint32_t));
        uint32_t *ls = calloc((size_t)2 * NS * NL, sizeof(uint32_t));
        uint64_t esc = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = reads[r].s; uint32_t n = reads[r].n;
            if (n == 0) continue;
            int sq, stdq; int32_t mean;
            read_sigma(s, n, &sq, &mean, &stdq);
            int inv_std = (1 << 20) / stdq;
            int TM = 352, RM = 256, BETA = 2;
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
                int ps = stepsign < 0 ? 1 : 0;
                int pv = prev < 0 ? 1 : 0;
                int c = (((agb * 6 + lvb) * 5 + pab) * 2 + ps) * 2 + pv;
                if (c < 0) c = 0; if (c >= NC) c = NC - 1;
                uint32_t u = (uint32_t)((ri << 1) ^ (ri >> 31));
                int h = (int)(u >> k); if (h >= NS - 1) { h = NS - 1; esc++; }
                int lo = (int)(u & (NL - 1));
                hc[(size_t)c * NS + h]++;
                if (h < NS - 1) {
                    lc[((size_t)c * NS + h) * NL + lo]++;
                    lg[(size_t)h * NL + lo]++;
                    la[((size_t)agb * NS + h) * NL + lo]++;
                    ll[((size_t)lvb * NS + h) * NL + lo]++;
                    lp[((size_t)pab * NS + h) * NL + lo]++;
                    lv[((size_t)pv * NS + h) * NL + lo]++;
                    ls[((size_t)ps * NS + h) * NL + lo]++;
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
                int reset = w > 128;
                if (reset) { stepsign = ri < 0 ? -1 : 1; }
                age = reset ? 0 : age + 1;
                prev = reset ? 0 : ri;
            }
        }
        double Hh = 0, Hlow_g = 0, Hlow_c = 0, Hlow_a = 0, Hlow_l = 0, Hlow_p = 0, Hlow_v = 0, Hlow_s = 0;
        for (int c = 0; c < NC; c++) Hh += H(hc + (size_t)c * NS, NS);
        for (int h = 0; h < NS - 1; h++) {
            Hlow_g += H(lg + (size_t)h * NL, NL);
            for (int c = 0; c < NC; c++) Hlow_c += H(lc + ((size_t)c * NS + h) * NL, NL);
            for (int a = 0; a < 9; a++) Hlow_a += H(la + ((size_t)a * NS + h) * NL, NL);
            for (int l = 0; l < 6; l++) Hlow_l += H(ll + ((size_t)l * NS + h) * NL, NL);
            for (int p = 0; p < 5; p++) Hlow_p += H(lp + ((size_t)p * NS + h) * NL, NL);
            for (int v = 0; v < 2; v++) Hlow_v += H(lv + ((size_t)v * NS + h) * NL, NL);
            for (int s = 0; s < 2; s++) Hlow_s += H(ls + ((size_t)s * NS + h) * NL, NL);
        }
        uint64_t th = table_bytes(hc, NC, NS);
        uint64_t tlg = table_bytes(lg, NS, NL);
        uint64_t tla = table_bytes(la, 9 * NS, NL);
        uint64_t tll = table_bytes(ll, 6 * NS, NL);
        uint64_t tlp = table_bytes(lp, 5 * NS, NL);
        uint64_t tlv = table_bytes(lv, 2 * NS, NL);
        uint64_t tls = table_bytes(ls, 2 * NS, NL);
        double N = (double)total;
        double escbits = (double)esc * (16.0 - k);
        printf("k=%d NS=%d: Hh=%.4f Hlow_g=%.4f Hlow_c=%.4f Hlow_a=%.4f Hlow_l=%.4f Hlow_p=%.4f Hlow_v=%.4f Hlow_s=%.4f esc=%.4f\n",
               k, NS, Hh / N, Hlow_g / N, Hlow_c / N, Hlow_a / N, Hlow_l / N, Hlow_p / N, Hlow_v / N, Hlow_s / N, escbits / N);
        printf("   tables: h=%llu low_g=%llu low_a=%llu low_l=%llu low_p=%llu low_v=%llu low_s=%llu\n",
               (unsigned long long)th, (unsigned long long)tlg, (unsigned long long)tla, (unsigned long long)tll, (unsigned long long)tlp, (unsigned long long)tlv, (unsigned long long)tls);
        printf("   totals: h+low_g=%.0f B (%.4f b/s)  h+low_a=%.0f B (%.4f b/s)  h+low_l=%.0f B (%.4f b/s)  h+low_c=%.0f B (%.4f b/s)\n",
               ((Hh + Hlow_g + escbits) / 8 + th + tlg + 14900), ((Hh + Hlow_g + escbits) / 8 + th + tlg + 14900) * 8 / N,
               ((Hh + Hlow_a + escbits) / 8 + th + tla + 14900), ((Hh + Hlow_a + escbits) / 8 + th + tla + 14900) * 8 / N,
               ((Hh + Hlow_l + escbits) / 8 + th + tll + 14900), ((Hh + Hlow_l + escbits) / 8 + th + tll + 14900) * 8 / N,
               ((Hh + Hlow_c + escbits) / 8 + th + 14900), ((Hh + Hlow_c + escbits) / 8 + th + 14900) * 8 / N);
        free(hc); free(lc); free(lg); free(la); free(ll); free(lp); free(lv); free(ls);
    }
    return 0;
}
