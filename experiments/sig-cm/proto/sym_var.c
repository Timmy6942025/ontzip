// Symbolization variants on best predictor (TM=352 RM=256 BETA=2) + E1080 context.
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
#define MAXSYM 256
typedef struct { int exact; int nseg; int w[10]; int nb[10]; int nsym; } SymDef;
static int sym_of(const SymDef *sd, int32_t ri, int *eb, uint32_t *ev) {
    int32_t a = ri < 0 ? -ri : ri; int neg = ri < 0;
    if (a <= sd->exact) { *eb = 0; *ev = 0; return a == 0 ? 0 : 1 + (a - 1) * 2 + neg; }
    int base = 1 + sd->exact * 2; int lo = sd->exact + 1;
    for (int k = 0; k < sd->nseg; k++) {
        int w = sd->w[k], nb = sd->nb[k];
        int hi = lo + w * nb;
        if (a < hi) {
            int d = a - lo; int ebk = 0; int ww = w; while (ww > 1) { ww >>= 1; ebk++; }
            *eb = ebk; *ev = (uint32_t)(d & (w - 1));
            return base + (d >> ebk) * 2 + neg;
        }
        base += nb * 2; lo = hi;
    }
    *eb = 32; *ev = (uint32_t)ri; return sd->nsym - 1;
}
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
        uint32_t f[MAXSYM]; uint64_t rem[MAXSYM]; uint64_t sum = 0;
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
    SymDef defs[8];
    int nd = 0;
    // A: exact 3, (2,12),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8),(256,8) = 144
    defs[nd].exact = 3; defs[nd].nseg = 8; { int w[8]={2,4,8,16,32,64,128,256}; int nb[8]={12,8,8,8,8,8,8,8}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 144; nd++;
    // E: exact 7, (2,16),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8) = 15+32+96+1=144
    defs[nd].exact = 7; defs[nd].nseg = 7; { int w[7]={2,4,8,16,32,64,128}; int nb[7]={16,8,8,8,8,8,8}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 144; nd++;
    // F: exact 3, (2,16),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8),(256,4) = 7+32+96+8+1=144
    defs[nd].exact = 3; defs[nd].nseg = 8; { int w[8]={2,4,8,16,32,64,128,256}; int nb[8]={16,8,8,8,8,8,8,4}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 144; nd++;
    // G: exact 5, (2,16),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8) = 11+32+96+1=140
    defs[nd].exact = 5; defs[nd].nseg = 7; { int w[7]={2,4,8,16,32,64,128}; int nb[7]={16,8,8,8,8,8,8}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 140; nd++;
    // H: exact 11, (2,16),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8) = 23+32+96+1=152
    defs[nd].exact = 11; defs[nd].nseg = 7; { int w[7]={2,4,8,16,32,64,128}; int nb[7]={16,8,8,8,8,8,8}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 152; nd++;
    // I: exact 3, (2,16),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8),(256,8) = 7+32+112+1=152
    defs[nd].exact = 3; defs[nd].nseg = 8; { int w[8]={2,4,8,16,32,64,128,256}; int nb[8]={16,8,8,8,8,8,8,8}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 152; nd++;
    // J: exact 3, (2,12),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8),(256,8) with 16 buckets for width 4? skip
    // K: exact 1, (2,16),(4,8),(8,8),(16,8),(32,8),(64,8),(128,8),(256,8) = 3+32+112+1=148
    defs[nd].exact = 1; defs[nd].nseg = 8; { int w[8]={2,4,8,16,32,64,128,256}; int nb[8]={16,8,8,8,8,8,8,8}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 148; nd++;
    // L: exact 3, (2,12),(4,16),(8,8),(16,8),(32,8),(64,8),(128,8),(256,8) = 7+24+32+96+1=160
    defs[nd].exact = 3; defs[nd].nseg = 8; { int w[8]={2,4,8,16,32,64,128,256}; int nb[8]={12,16,8,8,8,8,8,8}; memcpy(defs[nd].w,w,sizeof(w)); memcpy(defs[nd].nb,nb,sizeof(nb)); } defs[nd].nsym = 160; nd++;
    const char *names[8] = {"A(144)","E(144)","F(144)","G(140)","H(152)","I(152)","K(148)","L(160)"};
    uint32_t *cnts[8];
    for (int j = 0; j < nd; j++) cnts[j] = calloc((size_t)NC * defs[j].nsym, sizeof(uint32_t));
    uint64_t eb[8] = {0};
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
            for (int j = 0; j < nd; j++) {
                int e; uint32_t ev; int sy = sym_of(&defs[j], ri, &e, &ev);
                cnts[j][(size_t)c * defs[j].nsym + sy]++; eb[j] += e;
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
    double N = (double)total;
    for (int j = 0; j < nd; j++) {
        double bits = 0, qbits = 0;
        int nsym = defs[j].nsym;
        uint16_t *freq = malloc(sizeof(uint16_t) * nsym);
        for (int c = 0; c < NC; c++) {
            uint32_t *row = cnts[j] + (size_t)c * nsym;
            uint64_t tot = 0; int nz = 0;
            for (int i = 0; i < nsym; i++) if (row[i]) { tot += row[i]; nz++; }
            if (!tot) continue;
            for (int i = 0; i < nsym; i++) if (row[i]) bits += (double)row[i] * log2((double)tot / (double)row[i]);
            uint32_t f[MAXSYM]; uint64_t rem[MAXSYM]; uint64_t sum = 0;
            uint64_t R = 4096 - nz;
            for (int i = 0; i < nsym; i++) {
                if (row[i]) { uint64_t prod = (uint64_t)row[i] * R; uint64_t fl = prod / tot; rem[i] = prod - fl * tot; f[i] = (uint32_t)(1 + fl); sum += f[i]; }
                else { f[i] = 0; rem[i] = 0; }
            }
            uint64_t left = 4096 - sum;
            for (uint64_t k = 0; k < left; k++) {
                int best = -1; uint64_t bv = 0;
                for (int i = 0; i < nsym; i++) if (row[i] && rem[i] > bv) { bv = rem[i]; best = i; }
                if (best < 0) break;
                f[best]++; rem[best] = 0;
            }
            for (int i = 0; i < nsym; i++) { freq[i] = (uint16_t)f[i]; if (f[i]) qbits += (double)row[i] * log2(4096.0 / (double)f[i]); }
        }
        free(freq);
        uint64_t tb = table_bytes(cnts[j], NC, nsym);
        double total_bits = qbits + (double)eb[j];
        double total_bytes = total_bits / 8.0 + (double)tb + 14900.0;
        printf("%-8s nsym=%d exactH=%.4f qH=%.4f extra=%.4f table=%llu total=%.0f B (%.4f b/s)\n",
               names[j], nsym, (bits + eb[j]) / N, qbits / N, (double)eb[j] / N, (unsigned long long)tb, total_bytes, total_bytes * 8.0 / N);
    }
    return 0;
}
