// Signal F optimization exploration: context variants + predictor variants over sig-kalman.
// Build: clang -O3 -fwrapv -o opt opt.c -lm
#include "common.h"

#define NSYM 144
#define RBASE 8192
#define RRANGE 16385

typedef struct {
    int32_t ri;
    uint8_t age;      // capped 63
    uint8_t lv;       // 0..5 level bucket
    uint8_t mag;      // 0..4 prev residual magnitude bucket
    int8_t stepsign;  // -1/+1
    int32_t stepmag;  // |ri| at last reset (0 if none)
    int32_t act;      // EWMA of |ri| (Q4)
    int32_t slope;
    uint16_t stdq;
    uint8_t sigq;
    int32_t level;
    int32_t mean16;
    int32_t prev;     // previous residual (0 if reset)
    int32_t prev2;    // residual two back (0 if reset within 2)
    int32_t prevsign; // sign of previous residual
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
            // capture pre-update (causal) features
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
            if (i > 0) {
                ri = predA_step(&p, s[i]);
            }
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

static inline int bucket_abs(int32_t v, const int *th, int n) {
    int32_t a = v < 0 ? -v : v;
    int b = 0;
    while (b < n - 1 && a >= th[b + 1]) b++;
    return b;
}

// Context modes
static int ctx_of_mode(const Feat *f, int mode) {
    int lv = f->lv, mag = f->mag, sign = f->stepsign < 0 ? 1 : 0;
    int age = f->age;
    int ag4 = age < 2 ? age : age < 4 ? 2 : age < 8 ? 3 : 4;
    int ao = age < 16 ? 0 : 1;
    switch (mode) {
        case 0: // baseline 156
            return (int)((age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv) * 2 + sign);
        case 1: // baseline without stepsign (78)
            return age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv;
        case 2: { // finer age: 0,1,2,3,4-7,8-15,16+ with mag/lv/sign
            int ag = age < 4 ? age : age < 8 ? 4 : age < 16 ? 5 : 6;
            int base;
            if (ag < 4) base = ag * 6 + lv;
            else base = 24 + ((ag - 4) * 5 + mag) * 6 + lv;
            return (base * 2 + sign);
        }
        case 3: { // stepmag bucket at age 0/1
            int sm = f->stepmag < 16 ? 0 : f->stepmag < 32 ? 1 : f->stepmag < 64 ? 2 : 3;
            int base;
            if (age < 2) base = (age * 4 + sm) * 6 + lv;
            else if (age < 4) base = 48 + lv;
            else base = 54 + (ao * 5 + mag) * 6 + lv;
            return base * 2 + sign;
        }
        case 4: { // act EWMA bucket (4) x age4 x mag x lv x sign
            int ab = f->act < 8 ? 0 : f->act < 16 ? 1 : f->act < 32 ? 2 : 3;
            int base = ((ab * 5 + ag4) * 5 + mag) * 6 + lv;
            return base * 2 + sign;
        }
        case 5: { // act EWMA bucket (4) x age4 x lv x sign (no mag)
            int ab = f->act < 8 ? 0 : f->act < 16 ? 1 : f->act < 32 ? 2 : 3;
            int base = ((ab * 5 + ag4) * 6 + lv);
            return base * 2 + sign;
        }
        case 6: { // prev magnitude normalized by read std: |prev|*16/stdq
            int32_t pv = f->prev < 0 ? -f->prev : f->prev;
            int32_t nv = (int32_t)(((int64_t)pv * 16) / (f->stdq ? f->stdq : 1));
            int nm = nv < 4 ? 0 : nv < 8 ? 1 : nv < 16 ? 2 : nv < 32 ? 3 : 4;
            int base = age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + nm) * 6 + lv;
            return base * 2 + sign;
        }
        case 7: { // add prev2 sign/mag bucket
            int32_t p2 = f->prev2 < 0 ? -f->prev2 : f->prev2;
            int p2b = p2 < 4 ? 0 : p2 < 12 ? 1 : p2 < 32 ? 2 : 3;
            int base = age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv;
            return (base * 4 + p2b) * 2 + sign;
        }
        case 8: { // add slope bucket
            int32_t sl = f->slope < 0 ? -f->slope : f->slope;
            int sb = sl < 64 ? 0 : sl < 256 ? 1 : sl < 1024 ? 2 : 3;
            int base = age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv;
            return (base * 4 + sb) * 2 + sign;
        }
        case 9: { // add read sigma bucket (sigq)
            int sb = f->sigq < 40 ? 0 : f->sigq < 56 ? 1 : f->sigq < 72 ? 2 : 3;
            int base = age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv;
            return (base * 4 + sb) * 2 + sign;
        }
        case 10: { // finer level: 8 buckets (split lv 0..5 into 8 by dn)
            int64_t d = (int64_t)((f->level >> 8) - f->mean16);
            int64_t dn = (d * 16 * (int64_t)(1048576 / (f->stdq ? f->stdq : 1))) >> 20;
            int l8 = dn < -24 ? 0 : dn < -12 ? 1 : dn < -5 ? 2 : dn < 0 ? 3 : dn < 5 ? 4 : dn < 12 ? 5 : dn < 24 ? 6 : 7;
            int base = age < 2 ? age * 8 + l8 : age < 4 ? 16 + l8 : 24 + (ao * 5 + mag) * 8 + l8;
            return base * 2 + sign;
        }
        case 11: { // prev sign instead of step sign
            int ps = f->prevsign < 0 ? 1 : 0;
            int base = age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv;
            return base * 2 + ps;
        }
        case 12: { // baseline + stepmag bucket at age 0/1 + act bucket at age>=4
            int sm = f->stepmag < 16 ? 0 : f->stepmag < 32 ? 1 : f->stepmag < 64 ? 2 : 3;
            int ab = f->act < 8 ? 0 : f->act < 16 ? 1 : f->act < 32 ? 2 : 3;
            int base;
            if (age < 2) base = (age * 4 + sm) * 6 + lv;
            else if (age < 4) base = 48 + lv;
            else base = 54 + ((ab * 2 + ao) * 5 + mag) * 6 + lv;
            return base * 2 + sign;
        }
        case 13: { // baseline with mag x act combined (5x4=20) at age>=4
            int ab = f->act < 8 ? 0 : f->act < 16 ? 1 : f->act < 32 ? 2 : 3;
            int base;
            if (age < 2) base = age * 6 + lv;
            else if (age < 4) base = 12 + lv;
            else base = 18 + ((ao * 4 + ab) * 5 + mag) * 6 + lv;
            return base * 2 + sign;
        }
        case 14: { // age4 x mag x lv x sign, no ao (age>=4 merged)
            int base;
            if (age < 4) base = age * 6 + lv;
            else base = 24 + mag * 6 + lv;
            return base * 2 + sign;
        }
        case 15: { // age4 x mag x lv x sign + stepmag at age 0/1
            int sm = f->stepmag < 16 ? 0 : f->stepmag < 32 ? 1 : f->stepmag < 64 ? 2 : 3;
            int base;
            if (age < 2) base = (age * 4 + sm) * 6 + lv;
            else if (age < 4) base = 48 + lv;
            else base = 54 + mag * 6 + lv;
            return base * 2 + sign;
        }
        case 16: { // baseline + prev2 magnitude bucket (no sign)
            int32_t p2 = f->prev2 < 0 ? -f->prev2 : f->prev2;
            int p2b = p2 < 4 ? 0 : p2 < 12 ? 1 : p2 < 32 ? 2 : 3;
            int base = age < 2 ? age * 6 + lv : age < 4 ? 12 + lv : 18 + (ao * 5 + mag) * 6 + lv;
            return base * 4 + p2b;
        }
        case 17: { // baseline with lv only for age>=4? (drop lv at age 0/1)
            int base;
            if (age < 2) base = age * 6 + lv;
            else if (age < 4) base = 12 + lv;
            else base = 18 + (ao * 5 + mag) * 6 + lv;
            return base * 2 + sign;
        }
        case 18: { // baseline + act bucket only at age>=4 (no ao)
            int ab = f->act < 8 ? 0 : f->act < 16 ? 1 : f->act < 32 ? 2 : 3;
            int base;
            if (age < 2) base = age * 6 + lv;
            else if (age < 4) base = 12 + lv;
            else base = 18 + (ab * 5 + mag) * 6 + lv;
            return base * 2 + sign;
        }
        case 19: { // baseline + stepmag bucket at age 0/1 + prev2 at age>=4
            int sm = f->stepmag < 16 ? 0 : f->stepmag < 32 ? 1 : f->stepmag < 64 ? 2 : 3;
            int32_t p2 = f->prev2 < 0 ? -f->prev2 : f->prev2;
            int p2b = p2 < 4 ? 0 : p2 < 12 ? 1 : p2 < 32 ? 2 : 3;
            int base;
            if (age < 2) base = (age * 4 + sm) * 6 + lv;
            else if (age < 4) base = 48 + lv;
            else base = 54 + ((ao * 4 + p2b) * 5 + mag) * 6 + lv;
            return base * 2 + sign;
        }
        default:
            return 0;
    }
}

static int mode_nctx(int mode) {
    switch (mode) {
        case 0: return 156;
        case 1: return 78;
        case 2: return (24 + 3 * 5 * 6) * 2; // 252
        case 3: return (54 + 2 * 5 * 6) * 2; // 228
        case 4: return 4 * 5 * 5 * 6 * 2; // 1200
        case 5: return 4 * 5 * 6 * 2; // 240
        case 6: return 156;
        case 7: return 78 * 4 * 2; // 624
        case 8: return 78 * 4 * 2; // 624
        case 9: return 78 * 4 * 2; // 624
        case 10: return (24 + 2 * 5 * 8) * 2; // 208
        case 11: return 156;
        case 12: return (54 + 4 * 2 * 5 * 6) * 2; // 588
        case 13: return (18 + 2 * 4 * 5 * 6) * 2; // 516
        case 14: return (24 + 5 * 6) * 2; // 108
        case 15: return (54 + 5 * 6) * 2; // 168
        case 16: return 78 * 4; // 312
        case 17: return 156;
        case 18: return (18 + 4 * 5 * 6) * 2; // 276
        case 19: return (54 + 2 * 4 * 5 * 6) * 2; // 588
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
        int cx = ctx_of_mode(f, mode);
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
    double est = (rb + (double)extra) / 8.0 + tb + 4096;
    printf("ctx %2d %-44s nctx=%4d H=%.4f rANS=%.4f table=%6.0f est=%.0f B (%.4f b/s)\n",
           mode, name, nctx, h, bits, tb, est, est * 8.0 / (double)g_N);
    free(cnt); free(tot); free(csym);
}

// ---------- predictor variants ----------
typedef struct {
    int tmul;      // T = (sq*tmul + 80)/160, baseline 99
    int rnum;      // ramp = (sq*rnum + 5)/10, baseline 3
    int gain_scale; // percent, 100 = baseline
    int reset_w;   // w > reset_w resets (baseline 128)
    int one_state; // 1 = slope always 0
    int slope_damp; // percent damping on slope update (baseline 100)
} PParams;

static void eval_predictor(const PParams *pp, const char *name) {
    uint32_t *cnt = calloc((size_t)156 * RRANGE, sizeof(uint32_t));
    uint32_t *tot = calloc(156, sizeof(uint32_t));
    uint32_t *csym = calloc((size_t)156 * NSYM, sizeof(uint32_t));
    uint64_t extra = 0;
    uint64_t off = 0;
    for (int r = 0; r < g_c->n_reads; r++) {
        uint32_t n = g_c->n[r];
        if (n == 0) continue;
        const int16_t *s = g_c->sig[r];
        PredA p;
        predA_init(&p, s, n);
        p.T = (p.sigq * pp->tmul + 80) / 160;
        int32_t ramp0 = (p.sigq * pp->rnum + 5) / 10;
        p.ramp = ramp0 < 1 ? 1 : ramp0;
        p.inv_ramp = 32768 / p.ramp;
        p.t_lo = p.T - p.ramp;
        p.t_hi = p.T + p.ramp;
        for (uint32_t i = 1; i < n; i++) {
            int32_t ctx = predA_ctx(&p);
            int32_t x = s[i];
            int32_t pred = p.level + p.slope;
            int32_t rr = (x << 8) - pred;
            int32_t ri = (rr + 128) >> 8;
            int32_t a = ri < 0 ? -ri : ri;
            int32_t w0 = ((a - p.t_lo) * p.inv_ramp) >> 8;
            int32_t w1 = a <= p.t_lo ? 0 : w0;
            int32_t w = a >= p.t_hi ? 256 : w1;
            uint32_t ag32 = p.age < 63 ? p.age : 63;
            uint64_t g = GAINS[ag32 & 63];
            int32_t k0 = (int32_t)(g & 4294967295ULL);
            int32_t k1 = (int32_t)(g >> 32);
            k0 = (int32_t)(((int64_t)k0 * pp->gain_scale) / 100);
            k1 = (int32_t)(((int64_t)k1 * pp->gain_scale) / 100);
            if (pp->one_state) k1 = 0;
            int32_t lvl_u = pred + (int32_t)(((int64_t)ri * (int64_t)k0) >> 8);
            int32_t slp_u = p.slope + (int32_t)(((int64_t)ri * (int64_t)k1) >> 8);
            p.level = lvl_u + (int32_t)(((int64_t)w * (int64_t)((x << 8) - lvl_u)) >> 8);
            p.slope = slp_u - ((w * slp_u) >> 8);
            if (pp->slope_damp != 100) p.slope = (int32_t)(((int64_t)p.slope * pp->slope_damp) / 100);
            int reset = w > pp->reset_w;
            p.age = reset ? 0 : p.age + 1;
            p.prev = reset ? 0 : ri;
            p.stepsign = reset ? (ri < 0 ? -1 : 1) : p.stepsign;
            int idx = ri + RBASE;
            if (idx < 0) idx = 0;
            if (idx >= RRANGE) idx = RRANGE - 1;
            cnt[(size_t)ctx * RRANGE + idx]++;
            tot[ctx]++;
            uint64_t pk = sym_of(ri);
            csym[(size_t)ctx * NSYM + (pk & 255)]++;
            extra += (pk >> 8) & 255;
        }
        off += n;
    }
    double h = 0.0;
    for (int c = 0; c < 156; c++) if (tot[c]) h += entropy_counts(&cnt[(size_t)c * RRANGE], RRANGE, tot[c]) * (double)tot[c];
    h /= (double)g_N;
    double rb = 0, tb = 0;
    for (int c = 0; c < 156; c++) {
        double t = 0;
        rb += rans_ctx_cost(&csym[(size_t)c * NSYM], NSYM, 12, &t);
        tb += t;
    }
    double bits = (rb + (double)extra) / (double)g_N;
    double est = (rb + (double)extra) / 8.0 + tb + 4096;
    printf("pred %-40s H=%.4f rANS=%.4f table=%6.0f est=%.0f B (%.4f b/s)\n", name, h, bits, tb, est, est * 8.0 / (double)g_N);
    free(cnt); free(tot); free(csym);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_ontr(path);
    g_c = &c;
    printf("corpus: reads=%d samples=%llu\n", c.n_reads, (unsigned long long)c.total_samples);
    extract_features(&c);
    {
        uint32_t *h0 = calloc(RRANGE, sizeof(uint32_t));
        for (uint64_t i = 0; i < g_N; i++) {
            int idx = g_f[i].ri + RBASE;
            if (idx < 0) idx = 0;
            if (idx >= RRANGE) idx = RRANGE - 1;
            h0[idx]++;
        }
        printf("H0(g_f.ri)=%.4f first: ", entropy_counts(h0, RRANGE, g_N));
        for (int i = 0; i < 10; i++) printf("%d ", g_f[i].ri);
        printf("\n");
        free(h0);
    }
    printf("\n--- context variants ---\n");
    const char *names[] = {
        "baseline 156",
        "no stepsign 78",
        "finer age 0,1,2,3,4-7,8-15,16+",
        "stepmag bucket at age 0/1",
        "act EWMA x age4 x mag x lv x sign",
        "act EWMA x age4 x lv x sign",
        "prev mag normalized by read std",
        "add prev2 mag bucket",
        "add slope bucket",
        "add read sigma bucket",
        "finer level 8 buckets",
        "prev sign instead of step sign",
        "stepmag@0/1 + act@age>=4",
        "baseline + act x ao x mag",
        "age4 x mag x lv x sign (no ao)",
        "age4 x mag x lv x sign + stepmag@0/1",
        "baseline + prev2 mag (no sign)",
        "baseline (dup)",
        "baseline + act@age>=4 (no ao)",
        "stepmag@0/1 + prev2@age>=4",
    };
    for (int m = 0; m < 20; m++) {
        if (m == 17) continue;
        eval_context(m, names[m]);
    }
    printf("\n--- predictor variants (baseline ctx 156) ---\n");
    PParams base = {99, 3, 100, 128, 0, 100};
    eval_predictor(&base, "baseline");
    int tms[] = {80, 90, 95, 105, 110, 120, 130};
    for (int i = 0; i < 7; i++) {
        PParams p = base; p.tmul = tms[i];
        char nm[64]; snprintf(nm, sizeof(nm), "tmul=%d", tms[i]);
        eval_predictor(&p, nm);
    }
    int rns[] = {2, 4, 5, 6};
    for (int i = 0; i < 4; i++) {
        PParams p = base; p.rnum = rns[i];
        char nm[64]; snprintf(nm, sizeof(nm), "rnum=%d", rns[i]);
        eval_predictor(&p, nm);
    }
    int gs[] = {85, 92, 108, 115, 125};
    for (int i = 0; i < 5; i++) {
        PParams p = base; p.gain_scale = gs[i];
        char nm[64]; snprintf(nm, sizeof(nm), "gain_scale=%d%%", gs[i]);
        eval_predictor(&p, nm);
    }
    int rws[] = {64, 96, 160, 192};
    for (int i = 0; i < 4; i++) {
        PParams p = base; p.reset_w = rws[i];
        char nm[64]; snprintf(nm, sizeof(nm), "reset_w=%d", rws[i]);
        eval_predictor(&p, nm);
    }
    PParams p1 = base; p1.one_state = 1;
    eval_predictor(&p1, "one_state (slope=0)");
    int sds[] = {95, 98, 102, 105};
    for (int i = 0; i < 4; i++) {
        PParams p = base; p.slope_damp = sds[i];
        char nm[64]; snprintf(nm, sizeof(nm), "slope_damp=%d%%", sds[i]);
        eval_predictor(&p, nm);
    }
    return 0;
}
