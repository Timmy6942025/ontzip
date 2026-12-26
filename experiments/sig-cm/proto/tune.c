// Tune T/ramp coefficients of fixed-gain soft-reset predictor (H0 on full corpus).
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
#define MAXV 65536
static double entropy_i32(const int32_t *v, size_t n) {
    static uint32_t cnt[MAXV]; memset(cnt, 0, sizeof(cnt));
    for (size_t i = 0; i < n; i++) { int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < MAXV; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    return h;
}
static const uint64_t GAINS[64] = {
25769839492,51539635487,85899371113,120259108422,154618846371,188978584576,219043355589,253403093941,283467865014,313532636094,343597407177,377957145557,403726949345,433791720430,463856491514,493921262598,523986033682,549755837470,579820608554,605590412342,635655183425,661424987212,687194791000,712964594787,738734398574,764504202360,790274006147,816043809933,837518646423,863288450210,884763286699,910533090485,932007926975,953482763464,974957599953,996432436442,1017907272931,1039382109420,1060856945908,1078036815100,1099511651588,1116691520780,1133871389972,1155346226460,1172526095651,1189705964842,1206885834033,1219770735928,1236950605119,1254130474309,1267015376204,1284195245394,1297080147288,1309965049182,1322849951076,1340029820265,1352914722159,1361504656756,1374389558649,1387274460542,1400159362435,1408749297032,1421634198924,1430224133521};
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
    int32_t *res = malloc(sizeof(int32_t) * total);
    // precompute per-read sq
    int *sqs = malloc(sizeof(int) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        uint32_t hist[1024]; memset(hist, 0, sizeof(hist)); uint32_t total_d2 = 0;
        if (n >= 3) {
            uint32_t span = n - 2; uint32_t step = span > 8192 ? span / 8192 : 1;
            for (uint32_t j = 2; j < n; j += step) {
                int32_t d2 = (int32_t)s[j] - 2 * (int32_t)s[j-1] + (int32_t)s[j-2];
                int32_t a = d2 < 0 ? -d2 : d2; if (a > 1023) a = 1023;
                hist[a]++; total_d2++;
            }
        }
        uint32_t med = 0;
        if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
        uint32_t sq0 = (med * 2421 + 500) / 1000; sqs[r] = sq0 < 1 ? 1 : sq0 > 255 ? 255 : (int)sq0;
    }
    double tcoefs[7] = {0.50, 0.55, 0.60, 0.619, 0.65, 0.70, 0.75};
    double rcoefs[6] = {0.15, 0.20, 0.25, 0.30, 0.35, 0.40};
    for (int ti = 0; ti < 7; ti++) {
        for (int ri = 0; ri < 6; ri++) {
            size_t k = 0;
            for (uint64_t r = 0; r < n_reads; r++) {
                int16_t *s = reads[r].s; uint32_t n = reads[r].n;
                int sq = sqs[r];
                int T = (int)(sq * tcoefs[ti] + 0.5);
                int ramp = (int)(sq * rcoefs[ri] + 0.5); if (ramp < 1) ramp = 1;
                int inv_ramp = 32768 / ramp;
                int t_lo = T - ramp, t_hi = T + ramp;
                int level = (int)s[0] << 8, slope = 0, age = 0;
                for (uint32_t i = 1; i < n; i++) {
                    int x = s[i];
                    int pred = level + slope;
                    int rr = (x << 8) - pred;
                    int ri = (rr + 128) >> 8;
                    res[k + i] = ri;
                    int a = ri < 0 ? -ri : ri;
                    int w = a <= t_lo ? 0 : a >= t_hi ? 256 : ((a - t_lo) * inv_ramp) >> 8;
                    int ag = age < 63 ? age : 63;
                    uint64_t g = GAINS[ag];
                    int k0 = (int)(int32_t)(g & 4294967295u), k1 = (int)(int32_t)(g >> 32);
                    int lvl_u = pred + (int)(((int64_t)rr * k0) >> 16);
                    int slp_u = slope + (int)(((int64_t)rr * k1) >> 16);
                    level = (int)(((int64_t)(256 - w) * lvl_u + (int64_t)w * (x << 8)) >> 8);
                    slope = (int)(((int64_t)(256 - w) * slp_u) >> 8);
                    if (w > 128) { age = 0; } else { age++; }
                }
                res[k] = 0;
                k += n;
            }
            printf("T=%.3f ramp=%.2f H0=%.4f\n", tcoefs[ti], rcoefs[ri], entropy_i32(res, total)); fflush(stdout);
        }
    }
    return 0;
}
