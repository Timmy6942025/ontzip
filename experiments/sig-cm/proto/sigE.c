// Replicate signal E predictor/context and compare static entropy across predictors/contexts.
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

static int bucket_abs(int32_t r) {
    int a = r < 0 ? -r : r;
    if (a < 1) return 0; if (a < 2) return 1; if (a < 3) return 2; if (a < 5) return 3; if (a < 8) return 4;
    if (a < 12) return 5; if (a < 18) return 6; if (a < 27) return 7; if (a < 40) return 8; if (a < 60) return 9;
    if (a < 90) return 10; if (a < 135) return 11; if (a < 200) return 12; if (a < 300) return 13; return 14;
}
static int bucket_vol(int v) {
    if (v < 20) return 0; if (v < 32) return 1; if (v < 48) return 2; if (v < 72) return 3; if (v < 112) return 4; if (v < 180) return 5; return 6;
}
static int bucket_ageM(int d) {
    if (d < 1) return 0; if (d < 2) return 1; if (d < 4) return 2; if (d < 8) return 3;
    if (d < 16) return 4; if (d < 32) return 5; if (d < 64) return 6; if (d < 128) return 7; return 8;
}
static int bucket_lvlM(int d) {
    if (d < -64) return 0; if (d < -16) return 1; if (d < 0) return 2; if (d < 16) return 3; if (d < 64) return 4; return 5;
}
static int bucket_ageE(uint32_t age) {
    if (age < 1) return 0; if (age < 2) return 1; if (age < 3) return 2; if (age < 4) return 3; if (age < 8) return 4;
    if (age < 16) return 5; if (age < 32) return 6; if (age < 64) return 7; return 8;
}
static int bucket_pabE(int32_t prev) {
    int a = prev < 0 ? -prev : prev;
    if (a < 6) return 0; if (a < 12) return 1; if (a < 24) return 2; if (a < 48) return 3; return 4;
}
static int lvb_of(int32_t level, int32_t read_mean, int32_t inv_std) {
    int32_t dn = (int32_t)(((int64_t)((level >> 8) - read_mean) * 16 * (int64_t)inv_std) >> 20);
    int32_t dc = dn < -32 ? -32 : dn > 31 ? 31 : dn;
    return LV_TAB[(dc + 32) & 63];
}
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

typedef struct { int32_t level, slope, prev, age, vol_q, t_lo, t_hi, inv_ramp; } PM;
typedef struct { int32_t level, prev, age, stepsign, inv_std, sq, mean, T, ramp, inv_ramp, kmult; } PE;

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

#define NCTX_MAX 11340
#define NSYM 144
typedef struct { const char *name; int nctx; uint32_t *cnt; uint64_t extra_bits; } CtxStat;

static double ctx_entropy(CtxStat *cs) {
    double bits = 0.0;
    for (int c = 0; c < cs->nctx; c++) {
        uint32_t *row = cs->cnt + (size_t)c * NSYM;
        uint64_t tot = 0; for (int i = 0; i < NSYM; i++) tot += row[i];
        if (!tot) continue;
        for (int i = 0; i < NSYM; i++) if (row[i]) bits += (double)row[i] * log2((double)tot / (double)row[i]);
    }
    return bits + (double)cs->extra_bits;
}
// table bytes estimate using signal E's scheme (12-bit normalized freqs)
static uint64_t table_bytes(CtxStat *cs) {
    int nctx = cs->nctx;
    uint64_t bytes = (nctx + 7) / 8;
    uint16_t *freq = malloc(sizeof(uint16_t) * NSYM);
    for (int c = 0; c < nctx; c++) {
        uint32_t *row = cs->cnt + (size_t)c * NSYM;
        uint64_t total = 0; int nz = 0;
        for (int i = 0; i < NSYM; i++) if (row[i]) { total += row[i]; nz++; }
        if (!total) continue;
        uint32_t f[NSYM]; uint64_t rem[NSYM]; uint64_t sum = 0;
        uint64_t R = 4096 - nz;
        for (int i = 0; i < NSYM; i++) {
            if (row[i]) { uint64_t prod = (uint64_t)row[i] * R; uint64_t fl = prod / total; rem[i] = prod - fl * total; f[i] = (uint32_t)(1 + fl); sum += f[i]; }
            else { f[i] = 0; rem[i] = 0; }
        }
        uint64_t left = 4096 - sum;
        for (uint64_t k = 0; k < left; k++) {
            int best = -1; uint64_t bv = 0;
            for (int i = 0; i < NSYM; i++) if (row[i] && rem[i] > bv) { bv = rem[i]; best = i; }
            if (best < 0) break;
            f[best]++; rem[best] = 0;
        }
        for (int i = 0; i < NSYM; i++) freq[i] = (uint16_t)f[i];
        bytes += 18;
        for (int i = 0; i < NSYM; i++) if (freq[i]) bytes += (freq[i] >= 255 ? 3 : 1);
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
    printf("reads=%llu total=%zu\n", (unsigned long long)n_reads, total);
    // contexts
    enum { CE=0, CEp, CE2, CElj, CM, CMn, CMs, CMns, CMn_vol2, NCTX_DEFS };
    const char *names[NCTX_DEFS] = {"E540", "E540p", "E1080(prevsign)", "E1080(lj48)", "M5670", "M5670n", "M11340(stepsign)", "M11340n(stepsign)", "M5670n_vol2"};
    int nctxs[NCTX_DEFS] = {540, 540, 1080, 1080, 5670, 5670, 11340, 11340, 5670};
    CtxStat cs[NCTX_DEFS];
    for (int j = 0; j < NCTX_DEFS; j++) { cs[j].name = names[j]; cs[j].nctx = nctxs[j]; cs[j].cnt = calloc((size_t)nctxs[j] * NSYM, sizeof(uint32_t)); cs[j].extra_bits = 0; }
    uint32_t *h0 = calloc(65536, sizeof(uint32_t));
    uint64_t h0_n = 0;
    // per predictor
    for (int pmode = 0; pmode < 2; pmode++) {
        for (int j = 0; j < NCTX_DEFS; j++) { memset(cs[j].cnt, 0, (size_t)cs[j].nctx * NSYM * sizeof(uint32_t)); cs[j].extra_bits = 0; }
        memset(h0, 0, 65536 * sizeof(uint32_t)); h0_n = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = reads[r].s; uint32_t n = reads[r].n;
            if (n == 0) continue;
            int sq, stdq; int32_t mean;
            read_sigma(s, n, &sq, &mean, &stdq);
            int inv_std = (1 << 20) / stdq;
            PM pm; PE pe;
            if (pmode == 0) {
                int T = (sq * 99 + 80) / 160; int ramp0 = (sq * 3 + 5) / 10; int ramp = ramp0 < 1 ? 1 : ramp0;
                pm.level = (int32_t)s[0] << 8; pm.slope = 0; pm.prev = 0; pm.age = 0; pm.vol_q = 0;
                pm.t_lo = T - ramp; pm.t_hi = T + ramp; pm.inv_ramp = 32768 / ramp;
            } else {
                int t0 = (sq * 99 + 80) / 160; int T = (t0 * 288 + 128) >> 8;
                int r0 = (sq * 3 + 5) / 10; int r1 = (r0 * 320 + 128) >> 8; int ramp = r1 < 1 ? 1 : r1;
                int km0 = 256 + 4 * (sq - 48); int km = km0 < 128 ? 128 : km0 > 512 ? 512 : km0;
                pe.level = (int32_t)s[0] << 8; pe.prev = 0; pe.age = 0; pe.stepsign = 1; pe.inv_std = inv_std;
                pe.sq = sq; pe.mean = mean; pe.T = T; pe.ramp = ramp; pe.inv_ramp = 32768 / ramp; pe.kmult = km;
            }
            for (uint32_t i = 1; i < n; i++) {
                int32_t x = s[i];
                int32_t ri;
                int ctxs[NCTX_DEFS];
                if (pmode == 0) {
                    int32_t pred = pm.level + pm.slope;
                    int32_t q = pred >> 8, f = pred & 255;
                    int32_t pr = q + (f > 128 ? 1 : 0); if (pr < -32768) pr = -32768; if (pr > 32767) pr = 32767;
                    ri = x - pr;
                    int pb = bucket_abs(pm.prev), vb = bucket_vol(pm.vol_q), ab = bucket_ageM(pm.age);
                    int lb = bucket_lvlM((pm.level >> 8) - mean);
                    int lvb = lvb_of(pm.level, mean, inv_std);
                    int cm = ((pb * 7 + vb) * 9 + ab) * 6 + lb;
                    int cmn = ((pb * 7 + vb) * 9 + ab) * 6 + lvb;
                    int sgn = pm.prev < 0 ? 1 : 0;
                    ctxs[CE] = 0; ctxs[CEp] = 0; ctxs[CE2] = 0; ctxs[CElj] = 0;
                    ctxs[CM] = cm; ctxs[CMn] = cmn; ctxs[CMs] = cm * 2 + sgn; ctxs[CMns] = cmn * 2 + sgn;
                    ctxs[CMn_vol2] = cmn;
                    // update M
                    int a = ri < 0 ? -ri : ri;
                    int w = a <= pm.t_lo ? 0 : a >= pm.t_hi ? 256 : ((a - pm.t_lo) * pm.inv_ramp) >> 8;
                    int ag = pm.age < 63 ? pm.age : 63;
                    uint64_t g = GAINS[ag];
                    int k0 = (int)(int32_t)(g & 4294967295u), k1 = (int)(int32_t)(g >> 32);
                    int32_t rr = (x << 8) - pred;
                    int32_t lvl_u = pred + (int32_t)(((int64_t)rr * k0) >> 16);
                    int32_t slp_u = pm.slope + (int32_t)(((int64_t)rr * k1) >> 16);
                    pm.level = (int32_t)(((int64_t)(256 - w) * lvl_u + (int64_t)w * (x << 8)) >> 8);
                    pm.slope = (int32_t)(((int64_t)(256 - w) * slp_u) >> 8);
                    if (w > 128) { pm.age = 0; pm.prev = 0; } else { pm.age++; pm.prev = ri; }
                    pm.vol_q = (pm.vol_q * 9 + a * 4 + 5) / 10;
                } else {
                    int32_t pred = pe.level;
                    ri = (((x << 8) - pred) + 128) >> 8;
                    int lvb = lvb_of(pe.level, pe.mean, pe.inv_std);
                    int agb = bucket_ageE((uint32_t)pe.age);
                    int pab = bucket_pabE(pe.prev);
                    int base = (agb * 6 + lvb) * 5 + pab;
                    int ce = base * 2 + (pe.stepsign < 0 ? 1 : 0);
                    int cep = base * 2 + (pe.prev < 0 ? 1 : 0);
                    int lj = pe.prev; // lastjump not tracked separately here; use prev for lj variant? track below
                    ctxs[CE] = ce; ctxs[CEp] = cep; ctxs[CE2] = ce * 2 + (pe.prev < 0 ? 1 : 0);
                    ctxs[CElj] = ce * 2 + (pe.age == 0 && (pe.prev >= 48 || pe.prev <= -48) ? 1 : 0);
                    ctxs[CM] = 0; ctxs[CMn] = 0; ctxs[CMs] = 0; ctxs[CMns] = 0; ctxs[CMn_vol2] = 0;
                    // update E
                    int a = ri < 0 ? -ri : ri;
                    int t_lo = pe.T - pe.ramp, t_hi = pe.T + pe.ramp;
                    int w0 = ((a - t_lo) * pe.inv_ramp) >> 8;
                    int w1 = a <= t_lo ? 0 : w0;
                    int w = a >= t_hi ? 256 : w1;
                    int ag32 = pe.age < 63 ? pe.age : 63;
                    uint64_t g = GAINS[ag32 & 63];
                    int k0a = (int)(int32_t)(g & 4294967295u);
                    int k0 = (int)(((int64_t)k0a * pe.kmult) >> 8);
                    int32_t lvl_u = pred + (int32_t)(((int64_t)ri * k0) >> 8);
                    pe.level = lvl_u + (int32_t)(((int64_t)w * ((x << 8) - lvl_u)) >> 8);
                    int reset = w > 128;
                    if (reset) { pe.stepsign = ri < 0 ? -1 : 1; }
                    pe.age = reset ? 0 : pe.age + 1;
                    pe.prev = reset ? 0 : ri;
                }
                int eb; uint32_t ev; int sym = sym168(ri, &eb, &ev);
                h0[(ri + 32768) & 65535]++; h0_n++;
                for (int j = 0; j < NCTX_DEFS; j++) {
                    if (pmode == 0 && (j == CE || j == CEp || j == CE2 || j == CElj)) continue;
                    if (pmode == 1 && (j == CM || j == CMn || j == CMs || j == CMns || j == CMn_vol2)) continue;
                    int c = ctxs[j]; if (c < 0) c = 0; if (c >= cs[j].nctx) c = cs[j].nctx - 1;
                    cs[j].cnt[(size_t)c * NSYM + sym]++;
                    cs[j].extra_bits += eb;
                }
            }
        }
        double h0bits = 0.0;
        for (int i = 0; i < 65536; i++) if (h0[i]) h0bits += (double)h0[i] * log2((double)h0_n / (double)h0[i]);
        printf("\n=== predictor %s: H0=%.4f bits/sample ===\n", pmode == 0 ? "M(2-state GAINS)" : "E(1-state sigma-scaled)", h0bits / (double)h0_n);
        for (int j = 0; j < NCTX_DEFS; j++) {
            if (pmode == 0 && (j == CE || j == CEp || j == CE2 || j == CElj)) continue;
            if (pmode == 1 && (j == CM || j == CMn || j == CMs || j == CMns || j == CMn_vol2)) continue;
            double bits = ctx_entropy(&cs[j]);
            uint64_t tb = table_bytes(&cs[j]);
            double total_bytes = bits / 8.0 + (double)tb + 15000.0;
            printf("%-20s nctx=%5d H+extra=%.4f bits/sample  table=%7llu B  total=%.0f B (%.4f b/s)\n",
                   cs[j].name, cs[j].nctx, bits / (double)h0_n, (unsigned long long)tb, total_bytes, total_bytes * 8.0 / (double)h0_n);
            fflush(stdout);
        }
    }
    return 0;
}
