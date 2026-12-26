// Signal F optimization round 2: context combos (container-adjusted), table compression,
// per-read tmul oracle, lifting (even/odd), edge split on Kalman residuals.
// Build: clang -O3 -fwrapv -o opt2 opt2.c -lm
#include "common.h"

#define NSYM 144
#define RBASE 8192
#define RRANGE 16385

typedef struct {
    int32_t ri;
    uint8_t age;
    uint8_t lv;
    uint8_t mag;
    int8_t stepsign;
    int32_t stepmag;
    int32_t act;
    int32_t slope;
    uint16_t stdq;
    uint8_t sigq;
    int32_t level;
    int32_t mean16;
    int32_t prev;
    int32_t prev2;
    int32_t prevsign;
} Feat;

static Feat *g_f;
static uint64_t g_N;
static Corpus *g_c;

static void extract_features(const Corpus *c) {
    g_N = c->total_samples;
    g_f = malloc(sizeof(Feat) * g_N);
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        PredA p;
        predA_init(&p, s, n);
        int32_t act = 0;
        int32_t last_step = 0;
        int32_t prev = 0, prev2 = 0;
        int32_t prevsign = 0;
        for (uint32_t i = 0; i < n; i++) {
            Feat *f = &g_f[off + i];
            f->age = (uint8_t)(p.age < 63 ? p.age : 63);
            int64_t d = (int64_t)((p.level >> 8) - p.mean16);
            int64_t dn = (d * 16 * (int64_t)p.inv_std) >> 20;
            int64_t dnc = dn < -17 ? -17 : dn > 16 ? 16 : dn;
            f->lv = LVL_TAB[(dnc + 17) & 63];
            int32_t a = p.prev < 0 ? -p.prev : p.prev;
            int32_t ac = a > 63 ? 63 : a;
            f->mag = MAG_TAB[ac & 63];
            f->stepsign = (int8_t)p.stepsign;
            f->stepmag = last_step;
            f->act = act;
            f->slope = p.slope;
            f->stdq = (uint16_t)p.stdq;
            f->sigq = (uint8_t)p.sigq;
            f->level = p.level;
            f->mean16 = p.mean16;
            f->prev = prev;
            f->prev2 = prev2;
            f->prevsign = prevsign;
            int32_t ri = 0;
            if (i > 0) ri = predA_step(&p, s[i]);
            f->ri = ri;
            if (i > 0) {
                int32_t aa = ri < 0 ? -ri : ri;
                act += (aa - act) >> 3;
                if (p.age == 0) last_step = aa;
                prev2 = prev;
                prev = ri;
                prevsign = ri < 0 ? -1 : ri > 0 ? 1 : 0;
            }
        }
        off += n;
    }
}

static int ctx_mode(const Feat *f, int mode) {
    int lv = f->lv, mag = f->mag, sign = f->stepsign < 0 ? 1 : 0;
    int age = f->age;
    int ao = age < 16 ? 0 : 1;
    int sm = f->stepmag < 16 ? 0 : f->stepmag < 32 ? 1 : f->stepmag < 64 ? 2 : 3;
    int ab4 = f->act < 8 ? 0 : f->act < 16 ? 1 : f->act < 32 ? 2 : 3;
    int ab2 = f->act < 16 ? 0 : 1;
    int sb = f->sigq < 40 ? 0 : f->sigq < 56 ? 1 : f->sigq < 72 ? 2 : 3;
    int p2 = f->prev2 < 0 ? -f->prev2 : f->prev2;
    int p2b = p2 < 4 ? 0 : p2 < 12 ? 1 : p2 < 32 ? 2 : 3;
    int ps = f->prevsign < 0 ? 1 : 0;
    int64_t d = (int64_t)((f->level >> 8) - f->mean16);
    int64_t dn = (d * 16 * (int64_t)(1048576 / (f->stdq ? f->stdq : 1))) >> 20;
    int l8 = dn < -24 ? 0 : dn < -12 ? 1 : dn < -5 ? 2 : dn < 0 ? 3 : dn < 5 ? 4 : dn < 12 ? 5 : dn < 24 ? 6 : 7;
    switch (mode) {
        case 0: // baseline 156
            return (age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv) * 2 + sign;
        case 20: // stepmag@0/1 + prev sign (228)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + (ao * 5 + mag) * 6 + lv) * 2) + ps;
        case 21: // stepmag@0/1 + finer level 8 (304)
            return ((age < 2 ? (age * 4 + sm) * 8 + l8 : age < 4 ? 64 + l8 : 72 + (ao * 5 + mag) * 8 + l8) * 2) + sign;
        case 22: // stepmag@0/1 + act4@age>=4 (588)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + ((ab4 * 2 + ao) * 5 + mag) * 6 + lv) * 2) + sign;
        case 23: // stepmag@0/1 + act4@age>=4, no ao (348)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + (ab4 * 5 + mag) * 6 + lv) * 2) + sign;
        case 24: // stepmag@0/1 + act2@age>=4, with ao (348)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + ((ab2 * 2 + ao) * 5 + mag) * 6 + lv) * 2) + sign;
        case 25: // stepmag@0/1 + act2@age>=4, no ao (228)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + (ab2 * 5 + mag) * 6 + lv) * 2) + sign;
        case 26: // stepmag@0/1 + read sigma@age>=4 (588)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + ((sb * 2 + ao) * 5 + mag) * 6 + lv) * 2) + sign;
        case 27: // stepmag@0/1 + read sigma@age>=4, no ao (348)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + (sb * 5 + mag) * 6 + lv) * 2) + sign;
        case 28: // stepmag@0/1 + prev2@age>=4 (588)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + ((p2b * 2 + ao) * 5 + mag) * 6 + lv) * 2) + sign;
        case 29: // stepmag@0/1 + prev2@age>=4, no ao (348)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + (p2b * 5 + mag) * 6 + lv) * 2) + sign;
        case 30: // stepmag@0/1 + act4@age>=4 + prev sign (588)
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + ((ab4 * 2 + ao) * 5 + mag) * 6 + lv) * 2) + ps;
        case 31: // stepmag@0/1 + act4@age>=4, finer level 8 (784)
            return ((age < 2 ? (age * 4 + sm) * 8 + l8 : age < 4 ? 64 + l8 : 72 + ((ab4 * 2 + ao) * 5 + mag) * 8 + l8) * 2) + sign;
        case 32: // baseline + act4@age>=4 (no ao) (276)
            return ((age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ab4 * 5 + mag) * 6 + lv) * 2) + sign;
        case 33: // baseline + act4@age>=4 with ao (516)
            return ((age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + ((ab4 * 2 + ao) * 5 + mag) * 6 + lv) * 2) + sign;
        case 34: // stepmag@0/1 + act4@age>=4 + prev sign + finer level (784)
            return ((age < 2 ? (age * 4 + sm) * 8 + l8 : age < 4 ? 64 + l8 : 72 + ((ab4 * 2 + ao) * 5 + mag) * 8 + l8) * 2) + ps;
        case 35: // stepmag@0/1 + act4@age>=4, lv only 3 buckets at age>=4? keep lv, drop mag? (ab4*2+ao)*6+lv
            return ((age < 2 ? (age * 4 + sm) * 6 + lv : age < 4 ? 48 + lv : 54 + ((ab4 * 2 + ao) * 6 + lv) * 1) * 2) + sign;
        default:
            return 0;
    }
}

static int mode_nctx(int mode) {
    switch (mode) {
        case 0: return 156;
        case 20: return 228;
        case 21: return 304;
        case 22: return 588;
        case 23: return 348;
        case 24: return 348;
        case 25: return 228;
        case 26: return 588;
        case 27: return 348;
        case 28: return 588;
        case 29: return 348;
        case 30: return 588;
        case 31: return 784;
        case 32: return 276;
        case 33: return 516;
        case 34: return 784;
        case 35: return (54 + 2 * 4 * 6) * 2; // 348
        default: return 1;
    }
}

static void eval_context(int mode, const char *name) {
    int nctx = mode_nctx(mode);
    uint32_t *cnt = calloc((size_t)nctx * RRANGE, sizeof(uint32_t));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    uint32_t *csym = calloc((size_t)nctx * NSYM, sizeof(uint32_t));
    uint64_t extra = 0;
    for (uint64_t i = 0; i < g_N; i++) {
        const Feat *f = &g_f[i];
        int cx = ctx_mode(f, mode);
        if (cx < 0) cx = 0;
        if (cx >= nctx) cx = nctx - 1;
        int32_t ri = f->ri;
        int idx = ri + RBASE;
        if (idx < 0) idx = 0;
        if (idx >= RRANGE) idx = RRANGE - 1;
        cnt[(size_t)cx * RRANGE + idx]++;
        tot[cx]++;
        uint64_t pk = sym_of(ri);
        csym[(size_t)cx * NSYM + (pk & 255)]++;
        extra += (pk >> 8) & 255;
    }
    double h = 0.0;
    for (int c = 0; c < nctx; c++) if (tot[c]) h += entropy_counts(&cnt[(size_t)c * RRANGE], RRANGE, tot[c]) * (double)tot[c];
    h /= (double)g_N;
    double rb = 0, tb = 0;
    for (int c = 0; c < nctx; c++) {
        double t = 0;
        rb += rans_ctx_cost(&csym[(size_t)c * NSYM], NSYM, 12, &t);
        tb += t;
    }
    double bits = (rb + (double)extra) / (double)g_N;
    double payload = (rb + (double)extra) / 8.0;
    double est1 = payload + tb + 4096;
    double est16 = payload + 16.0 * tb + 16.0 * 4096;
    printf("ctx %2d %-44s nctx=%4d H=%.4f rANS=%.4f table=%6.0f est1=%.0f est16=%.0f (%.4f b/s)\n",
           mode, name, nctx, h, bits, tb, est1, est16, est16 * 8.0 / (double)g_N);
    free(cnt); free(tot); free(csym);
}

// ---------- table compression analysis ----------
static void table_analysis(int mode, const char *name) {
    int nctx = mode_nctx(mode);
    uint32_t *csym = calloc((size_t)nctx * NSYM, sizeof(uint32_t));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (uint64_t i = 0; i < g_N; i++) {
        const Feat *f = &g_f[i];
        int cx = ctx_mode(f, mode);
        if (cx < 0) cx = 0;
        if (cx >= nctx) cx = nctx - 1;
        uint64_t pk = sym_of(f->ri);
        csym[(size_t)cx * NSYM + (pk & 255)]++;
        tot[cx]++;
    }
    // quantize frequencies to 12 bits
    uint16_t *freq = calloc((size_t)nctx * NSYM, sizeof(uint16_t));
    for (int c = 0; c < nctx; c++) {
        uint64_t total = tot[c];
        if (!total) continue;
        int nz = 0;
        for (int s = 0; s < NSYM; s++) if (csym[(size_t)c * NSYM + s]) nz++;
        uint64_t T = 4096, R = T - (uint64_t)nz, sum = 0;
        uint64_t *rem = calloc(NSYM, sizeof(uint64_t));
        for (int s = 0; s < NSYM; s++) {
            uint32_t cnt = csym[(size_t)c * NSYM + s];
            if (cnt) {
                uint64_t prod = (uint64_t)cnt * R;
                uint64_t fl = prod / total;
                freq[(size_t)c * NSYM + s] = (uint16_t)(1 + fl);
                rem[s] = prod - fl * total;
                sum += 1 + fl;
            }
        }
        uint64_t left = T - sum;
        while (left > 0) {
            int best = -1; uint64_t bv = 0;
            for (int s = 0; s < NSYM; s++) if (csym[(size_t)c * NSYM + s] && rem[s] > bv) { bv = rem[s]; best = s; }
            if (best < 0) break;
            freq[(size_t)c * NSYM + best]++;
            rem[best] = 0;
            left--;
        }
        free(rem);
    }
    // current encoding: 18B bitmap + 1B (<255) or 3B (>=255)
    long cur = 0, xor_bm = 0, varint7 = 0, xor_varint = 0, delta_freq = 0;
    long n_ge255 = 0, n_ge128 = 0, n_nz = 0;
    uint8_t prev_bm[18]; memset(prev_bm, 0, sizeof(prev_bm));
    int prev_freq[NSYM]; memset(prev_freq, 0, sizeof(prev_freq));
    for (int c = 0; c < nctx; c++) {
        if (!tot[c]) continue;
        uint8_t bm[18]; memset(bm, 0, sizeof(bm));
        for (int s = 0; s < NSYM; s++) if (freq[(size_t)c * NSYM + s]) bm[s >> 3] |= (uint8_t)(1 << (s & 7));
        int bm_xor_bytes = 0;
        for (int b = 0; b < 18; b++) if ((bm[b] ^ prev_bm[b]) != 0) bm_xor_bytes++;
        cur += 18; xor_bm += 18 + bm_xor_bytes; // 18 + nonzero xor bytes (simple)
        for (int s = 0; s < NSYM; s++) {
            uint16_t f = freq[(size_t)c * NSYM + s];
            if (!f) continue;
            n_nz++;
            if (f >= 255) n_ge255++;
            if (f >= 128) n_ge128++;
            cur += f >= 255 ? 3 : 1;
            varint7 += f < 128 ? 1 : 2;
            int df = (int)f - prev_freq[s];
            delta_freq += (df >= -64 && df < 64) ? 1 : 2;
        }
        memcpy(prev_bm, bm, 18);
        for (int s = 0; s < NSYM; s++) prev_freq[s] = freq[(size_t)c * NSYM + s];
    }
    printf("table %-30s nctx=%d nz=%ld ge128=%ld ge255=%ld | cur=%ld B  bm_xor=%ld B  varint7=%ld B  delta_freq=%ld B\n",
           name, nctx, n_nz, n_ge128, n_ge255, cur, xor_bm, varint7, delta_freq);
    free(csym); free(tot); free(freq);
}

// ---------- per-read tmul oracle (proxy cost) ----------
static void per_read_tmul(const Corpus *c) {
    int tms[] = {95, 100, 105, 110, 115, 120};
    int ntm = 6;
    double base_cost = 0, oracle_cost = 0;
    int pick[6] = {0};
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        double costs[6];
        for (int ti = 0; ti < ntm; ti++) {
            PredA p;
            predA_init(&p, s, n);
            p.T = (p.sigq * tms[ti] + 80) / 160;
            int32_t ramp0 = (p.sigq * 3 + 5) / 10;
            p.ramp = ramp0 < 1 ? 1 : ramp0;
            p.inv_ramp = 32768 / p.ramp;
            p.t_lo = p.T - p.ramp;
            p.t_hi = p.T + p.ramp;
            double cost = 0;
            for (uint32_t i = 1; i < n; i++) {
                int32_t ri = predA_step(&p, s[i]);
                int32_t a = ri < 0 ? -ri : ri;
                cost += log2(1.0 + (double)a);
            }
            costs[ti] = cost;
        }
        int best = 0;
        for (int ti = 1; ti < ntm; ti++) if (costs[ti] < costs[best]) best = ti;
        pick[best]++;
        base_cost += costs[1]; // tmul=100
        oracle_cost += costs[best];
    }
    printf("per-read tmul oracle (proxy sum log2(1+|ri|)): base=%.1f oracle=%.1f gain=%.1f bits (%.4f bits/sample); picks:",
           base_cost, oracle_cost, base_cost - oracle_cost, (base_cost - oracle_cost) / (double)g_N);
    for (int ti = 0; ti < ntm; ti++) printf(" %d:%d", tms[ti], pick[ti]);
    printf("\n");
}

// ---------- lifting (even/odd) ----------
static void lifting_test(const Corpus *c) {
    // Even samples: Kalman predictor on subsampled signal (spacing 2).
    // Odd samples: predicted from average of neighbors (evens), with optional step flag.
    uint64_t N = c->total_samples;
    uint64_t ne = 0, no = 0;
    uint32_t *cnt_e = calloc(RRANGE, sizeof(uint32_t));
    uint32_t *cnt_o = calloc(RRANGE, sizeof(uint32_t));
    uint32_t *cnt_o_ctx = calloc(64 * RRANGE, sizeof(uint32_t));
    uint32_t tot_o_ctx[64]; memset(tot_o_ctx, 0, sizeof(tot_o_ctx));
    uint64_t extra_e = 0, extra_o = 0;
    uint32_t *csym_e = calloc(156 * NSYM, sizeof(uint32_t));
    uint32_t *csym_o = calloc(64 * NSYM, sizeof(uint32_t));
    uint32_t tot_e_ctx[156]; memset(tot_e_ctx, 0, sizeof(tot_e_ctx));
    uint64_t flag_bits = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n < 4) continue;
        const int16_t *s = c->sig[r];
        // build even subsample
        uint32_t ne_r = (n + 1) / 2;
        int16_t *ev = malloc(sizeof(int16_t) * ne_r);
        for (uint32_t k = 0; k < ne_r; k++) ev[k] = s[2 * k];
        PredA p;
        predA_init(&p, ev, ne_r);
        for (uint32_t k = 1; k < ne_r; k++) {
            int32_t ctx = predA_ctx(&p);
            int32_t ri = predA_step(&p, ev[k]);
            int idx = ri + RBASE; if (idx < 0) idx = 0; if (idx >= RRANGE) idx = RRANGE - 1;
            cnt_e[idx]++;
            ne++;
            uint64_t pk = sym_of(ri);
            csym_e[(size_t)ctx * NSYM + (pk & 255)]++;
            tot_e_ctx[ctx]++;
            extra_e += (pk >> 8) & 255;
        }
        free(ev);
        // odd samples
        int32_t prev_odd = 0;
        for (uint32_t i = 1; i < n; i += 2) {
            int32_t x = s[i];
            int32_t left = s[i - 1];
            int32_t right = (i + 1 < n) ? s[i + 1] : left;
            int32_t pred = (left + right) / 2;
            int32_t diff = right - left;
            int32_t ad = diff < 0 ? -diff : diff;
            // if step between neighbors, pick side closer to x (1 bit flag) - encoder choice
            int flag = 0;
            if (ad > 40) {
                int32_t dl = x - left, dr = x - right;
                int32_t adl = dl < 0 ? -dl : dl, adr = dr < 0 ? -dr : dr;
                if (adr < adl) { pred = right; flag = 1; }
                else pred = left;
                flag_bits += 1;
            }
            int32_t ri = x - pred;
            int idx = ri + RBASE; if (idx < 0) idx = 0; if (idx >= RRANGE) idx = RRANGE - 1;
            cnt_o[idx]++;
            no++;
            int32_t a = ri < 0 ? -ri : ri;
            int32_t pa = prev_odd < 0 ? -prev_odd : prev_odd;
            int ab = pa < 4 ? 0 : pa < 8 ? 1 : pa < 16 ? 2 : pa < 32 ? 3 : 4;
            int db = ad < 8 ? 0 : ad < 16 ? 1 : ad < 32 ? 2 : ad < 64 ? 3 : 4;
            int cx = (db * 5 + ab) & 63;
            cnt_o_ctx[(size_t)cx * RRANGE + idx]++;
            tot_o_ctx[cx]++;
            uint64_t pk = sym_of(ri);
            csym_o[(size_t)cx * NSYM + (pk & 255)]++;
            extra_o += (pk >> 8) & 255;
            prev_odd = ri;
        }
    }
    double he0 = entropy_counts(cnt_e, RRANGE, ne);
    double ho0 = entropy_counts(cnt_o, RRANGE, no);
    double he_ctx = 0;
    for (int k = 0; k < 156; k++) if (tot_e_ctx[k]) he_ctx += entropy_counts(&csym_e[(size_t)k * NSYM], NSYM, tot_e_ctx[k]) * (double)tot_e_ctx[k];
    he_ctx = he_ctx / (double)ne + (double)extra_e / (double)ne;
    double ho_ctx = 0;
    for (int k = 0; k < 64; k++) if (tot_o_ctx[k]) ho_ctx += entropy_counts(&csym_o[(size_t)k * NSYM], NSYM, tot_o_ctx[k]) * (double)tot_o_ctx[k];
    ho_ctx = ho_ctx / (double)no + (double)extra_o / (double)no;
    double total = (he_ctx * (double)ne + ho_ctx * (double)no) / (double)N + (double)flag_bits / (double)N;
    printf("lifting: even n=%llu H0=%.4f Hctx=%.4f | odd n=%llu H0=%.4f Hctx=%.4f | flag=%.4f b/s | total=%.4f b/s\n",
           (unsigned long long)ne, he0, he_ctx, (unsigned long long)no, ho0, ho_ctx, (double)flag_bits / (double)N, total);
    free(cnt_e); free(cnt_o); free(cnt_o_ctx); free(csym_e); free(csym_o);
}

// ---------- edge split on Kalman residuals ----------
static void edge_on_kalman(const Corpus *c, int T) {
    // mask = |ri| > T; streams: mask (ctx: age, prev mask), delta (ri on edges), res (ri on non-edges)
    uint64_t N = g_N;
    uint64_t n_edge = 0, n_res = 0;
    uint32_t mctx[32][2]; memset(mctx, 0, sizeof(mctx));
    uint32_t *cnt_d = calloc(RRANGE, sizeof(uint32_t));
    uint32_t *cnt_r = calloc(156 * RRANGE, sizeof(uint32_t));
    uint32_t tot_r[156]; memset(tot_r, 0, sizeof(tot_r));
    uint32_t *cnt_d_ctx = calloc(156 * RRANGE, sizeof(uint32_t));
    uint32_t tot_d[156]; memset(tot_d, 0, sizeof(tot_d));
    int prev_mask = 0;
    for (uint64_t i = 0; i < N; i++) {
        const Feat *f = &g_f[i];
        int32_t ri = f->ri;
        int32_t a = ri < 0 ? -ri : ri;
        int m = a > T;
        int ag = f->age < 2 ? f->age : f->age < 4 ? 2 : f->age < 8 ? 3 : 4;
        int mc = ag * 2 + prev_mask;
        mctx[mc][m]++;
        int idx = ri + RBASE; if (idx < 0) idx = 0; if (idx >= RRANGE) idx = RRANGE - 1;
        int cx = ctx_mode(f, 0);
        if (m) {
            n_edge++;
            cnt_d[idx]++;
            cnt_d_ctx[(size_t)cx * RRANGE + idx]++;
            tot_d[cx]++;
        } else {
            n_res++;
            cnt_r[(size_t)cx * RRANGE + idx]++;
            tot_r[cx]++;
        }
        prev_mask = m;
    }
    double hm = 0;
    for (int k = 0; k < 32; k++) {
        uint32_t t = mctx[k][0] + mctx[k][1];
        if (t) hm += entropy_counts(mctx[k], 2, t) * (double)t;
    }
    hm /= (double)N;
    double hd0 = entropy_counts(cnt_d, RRANGE, n_edge);
    double hd_ctx = 0;
    for (int k = 0; k < 156; k++) if (tot_d[k]) hd_ctx += entropy_counts(&cnt_d_ctx[(size_t)k * RRANGE], RRANGE, tot_d[k]) * (double)tot_d[k];
    hd_ctx /= (double)(n_edge ? n_edge : 1);
    double hr_ctx = 0;
    for (int k = 0; k < 156; k++) if (tot_r[k]) hr_ctx += entropy_counts(&cnt_r[(size_t)k * RRANGE], RRANGE, tot_r[k]) * (double)tot_r[k];
    hr_ctx /= (double)(n_res ? n_res : 1);
    double rate = (double)n_edge / (double)N;
    double total = hm + rate * hd_ctx + (1.0 - rate) * hr_ctx;
    printf("edge-on-kalman T=%d: rate=%.4f Hmask=%.4f Hdelta(H0=%.4f,ctx=%.4f) Hres=%.4f -> total=%.4f b/s\n",
           T, rate, hm, hd0, hd_ctx, hr_ctx, total);
    free(cnt_d); free(cnt_r); free(cnt_d_ctx);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_ontr(path);
    g_c = &c;
    printf("corpus: reads=%d samples=%llu\n", c.n_reads, (unsigned long long)c.total_samples);
    extract_features(&c);
    printf("\n--- context combos (est1 = single-block, est16 = 16-block container approx) ---\n");
    struct { int m; const char *n; } modes[] = {
        {0, "baseline 156"},
        {20, "stepmag@0/1 + prev sign (228)"},
        {21, "stepmag@0/1 + finer level 8 (304)"},
        {22, "stepmag@0/1 + act4@age>=4 + ao (588)"},
        {23, "stepmag@0/1 + act4@age>=4 no ao (348)"},
        {24, "stepmag@0/1 + act2@age>=4 + ao (348)"},
        {25, "stepmag@0/1 + act2@age>=4 no ao (228)"},
        {26, "stepmag@0/1 + sigma@age>=4 + ao (588)"},
        {27, "stepmag@0/1 + sigma@age>=4 no ao (348)"},
        {28, "stepmag@0/1 + prev2@age>=4 + ao (588)"},
        {29, "stepmag@0/1 + prev2@age>=4 no ao (348)"},
        {30, "stepmag@0/1 + act4@age>=4 + prev sign (588)"},
        {31, "stepmag@0/1 + act4@age>=4 + lvl8 (784)"},
        {32, "baseline + act4@age>=4 no ao (276)"},
        {33, "baseline + act4@age>=4 + ao (516)"},
        {34, "stepmag@0/1 + act4@age>=4 + prevsign + lvl8 (784)"},
        {35, "stepmag@0/1 + act4@age>=4 no mag (348)"},
    };
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) eval_context(modes[i].m, modes[i].n);
    printf("\n--- table compression ---\n");
    table_analysis(0, "baseline 156");
    table_analysis(22, "stepmag+act4+ao 588");
    table_analysis(23, "stepmag+act4 no ao 348");
    printf("\n--- per-read tmul oracle ---\n");
    per_read_tmul(&c);
    printf("\n--- lifting ---\n");
    lifting_test(&c);
    printf("\n--- edge split on Kalman residuals ---\n");
    edge_on_kalman(&c, 30);
    edge_on_kalman(&c, 45);
    edge_on_kalman(&c, 60);
    return 0;
}
