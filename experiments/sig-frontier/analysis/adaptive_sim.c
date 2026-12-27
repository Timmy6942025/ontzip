// Online adaptive symbol-model simulation (no table transmission except one global prior table).
#include "pred.h"

static inline double fast_log2_u64(uint64_t x) {
    if (x == 0) return -100.0;
    int e = 63 - __builtin_clzll(x);
    uint64_t m = x << (63 - e); // top bit at 63
    uint32_t idx = (uint32_t)((m >> 53) & 1023); // 10-bit mantissa
    // log2(1 + idx/1024) table computed on the fly? use static table
    static double tab[1025]; static int init = 0;
    if (!init) { for (int i = 0; i <= 1024; i++) tab[i] = log2(1.0 + i / 1024.0); init = 1; }
    return (double)e + tab[idx];
}

typedef struct {
    int nctx, nsym;
    uint16_t *cnt;
    uint32_t *tot;
    uint32_t *prior; // nctx*nsym fixed point sum 65536
    int alpha, limit;
    int reset_per_read;
    double bits;
} Model;

static void model_init(Model *m, int nctx, int nsym, const uint32_t *prior, int alpha, int limit, int reset_per_read) {
    m->nctx = nctx; m->nsym = nsym; m->alpha = alpha; m->limit = limit; m->reset_per_read = reset_per_read;
    m->cnt = calloc((size_t)nctx * nsym, sizeof(uint16_t));
    m->tot = calloc((size_t)nctx, sizeof(uint32_t));
    m->prior = malloc((size_t)nctx * nsym * sizeof(uint32_t));
    memcpy(m->prior, prior, (size_t)nctx * nsym * sizeof(uint32_t));
    m->bits = 0;
}
static inline double model_p(Model *m, uint32_t ctx, uint32_t sym) {
    size_t idx = (size_t)ctx * m->nsym + sym;
    uint64_t num = (uint64_t)m->cnt[idx] * 65536ULL + (uint64_t)m->alpha * m->prior[idx];
    uint64_t den = ((uint64_t)m->tot[ctx] + (uint64_t)m->alpha) * 65536ULL;
    return (double)num / (double)den;
}
static inline void model_update(Model *m, uint32_t ctx, uint32_t sym) {
    size_t idx = (size_t)ctx * m->nsym + sym;
    m->cnt[idx]++;
    uint32_t t = ++m->tot[ctx];
    if (t >= (uint32_t)m->limit) {
        uint16_t *c = m->cnt + (size_t)ctx * m->nsym;
        uint32_t nt = 0;
        for (int s = 0; s < m->nsym; s++) { c[s] = (uint16_t)((c[s] + 1) >> 1); nt += c[s]; }
        m->tot[ctx] = nt;
    }
}
static void model_reset(Model *m) {
    memset(m->cnt, 0, (size_t)m->nctx * m->nsym * sizeof(uint16_t));
    memset(m->tot, 0, (size_t)m->nctx * sizeof(uint32_t));
}

#define NM 13
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/tmp/sig_frontier/plasmid.ontr";
    Corpus c = load_corpus(path);
    // config selection
    uint32_t *counts=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    uint16_t *freq=calloc((size_t)NCTX*NSYM,sizeof(uint16_t));
    uint16_t *log2t=calloc(8193,sizeof(uint16_t));
    for(int f=2;f<=8192;f++)log2t[f]=log2_fix(f);
    ReadSigma *rs=malloc(sizeof(ReadSigma)*c.n_reads);
    uint8_t *cfgs=calloc(c.n_reads,1);
    for(uint64_t r=0;r<c.n_reads;r++)rs[r]=read_sigma(c.sigs[r],c.lens[r]);
    for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],0,counts);
    normalize(counts,NCTX,NSYM,freq);
    for(int it=0;it<2;it++){
        for(uint64_t r=0;r<c.n_reads;r++){
            uint32_t n=c.lens[r]; if(n<=1)continue;
            uint32_t nn=n>SUB?SUB:n; uint64_t best=~0ULL; int bc=0;
            for(int ci=0;ci<NCFG;ci++){uint64_t cost=eval_cfg(c.sigs[r],nn,rs[r],ci,freq,log2t);if(cost<best){best=cost;bc=ci;}}
            cfgs[r]=(uint8_t)bc;
        }
        memset(counts,0,(size_t)NCTX*NSYM*sizeof(uint32_t));
        for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],counts);
        normalize(counts,NCTX,NSYM,freq);
    }
    free(freq); free(log2t);
    // global base1080 prior (in-sample counts; transmitted once ~30KB)
    uint32_t *prior1080 = calloc((size_t)NCTX*NSYM, sizeof(uint32_t));
    for (int cc = 0; cc < NCTX; cc++) {
        uint64_t tot = 0; for (int s = 0; s < NSYM; s++) tot += counts[(size_t)cc*NSYM+s] + 1;
        uint32_t acc = 0;
        for (int s = 0; s < NSYM; s++) {
            uint32_t v = (uint32_t)(((counts[(size_t)cc*NSYM+s] + 1) * 65536ULL + tot/2) / tot);
            if (v < 1) v = 1;
            prior1080[(size_t)cc*NSYM+s] = v; acc += v;
        }
        (void)acc;
    }
    free(counts);
    // coarse360 prior: aggregate base1080 contexts (mode 1 mapping)
    uint32_t *prior360 = calloc((size_t)360*NSYM, sizeof(uint32_t));
    {
        uint64_t *agg = calloc((size_t)360*NSYM, sizeof(uint64_t));
        for (int cc = 0; cc < NCTX; cc++) {
            int a9 = cc / 120, rem = cc % 120, lvb = rem / 20, rem2 = rem % 20, pab5 = rem2 / 4, rem3 = rem2 % 4, pv = rem3 / 2, s2 = rem3 % 2;
            int a5 = a9 < 4 ? a9 : 4;
            int pab3 = pab5 == 0 ? 0 : pab5 <= 2 ? 1 : 2;
            int mc = ((((a5*6+lvb)*3+pab3)*2+pv)*2+s2);
            for (int s = 0; s < NSYM; s++) agg[(size_t)mc*NSYM+s] += prior1080[(size_t)cc*NSYM+s];
        }
        for (int cc = 0; cc < 360; cc++) {
            uint64_t tot = 0; for (int s = 0; s < NSYM; s++) tot += agg[(size_t)cc*NSYM+s] + 1;
            uint32_t acc = 0;
            for (int s = 0; s < NSYM; s++) { uint32_t v = (uint32_t)(((agg[(size_t)cc*NSYM+s]+1)*65536ULL + tot/2)/tot); if (v<1) v=1; prior360[(size_t)cc*NSYM+s] = v; acc += v; }
            (void)acc;
        }
        free(agg);
    }
    // fine priors: replicate base prior 4x/8x/9x
    uint32_t *prior4 = malloc((size_t)NCTX*4*NSYM*sizeof(uint32_t));
    uint32_t *prior8 = malloc((size_t)NCTX*8*NSYM*sizeof(uint32_t));
    uint32_t *prior9 = malloc((size_t)NCTX*9*NSYM*sizeof(uint32_t));
    for (int k = 0; k < 4; k++) memcpy(prior4 + (size_t)k*NCTX*NSYM, prior1080, (size_t)NCTX*NSYM*sizeof(uint32_t));
    for (int k = 0; k < 8; k++) memcpy(prior8 + (size_t)k*NCTX*NSYM, prior1080, (size_t)NCTX*NSYM*sizeof(uint32_t));
    for (int k = 0; k < 9; k++) memcpy(prior9 + (size_t)k*NCTX*NSYM, prior1080, (size_t)NCTX*NSYM*sizeof(uint32_t));
    Model M[NM];
    model_init(&M[0], NCTX, NSYM, prior1080, 32, 4096, 0);
    model_init(&M[1], NCTX, NSYM, prior1080, 8, 4096, 0);
    model_init(&M[2], NCTX, NSYM, prior1080, 128, 4096, 0);
    model_init(&M[3], NCTX, NSYM, prior1080, 32, 16384, 0);
    model_init(&M[4], NCTX, NSYM, prior1080, 32, 4096, 1);
    model_init(&M[5], 360, NSYM, prior360, 32, 4096, 0);
    model_init(&M[6], NCTX*4, NSYM, prior4, 32, 4096, 0);
    model_init(&M[7], NCTX*4, NSYM, prior4, 32, 4096, 0);
    model_init(&M[8], NCTX*4, NSYM, prior4, 32, 4096, 0);
    model_init(&M[9], NCTX*8, NSYM, prior8, 32, 4096, 0);
    model_init(&M[10], NCTX*9, NSYM, prior9, 32, 4096, 0);
    // M11 fixed mix (M0,M6,M7,M8), M12 adaptive mix same, M13 adaptive mix (M0,M6,M7,M8,M9,M10)
    double bits[NM]; for (int i = 0; i < NM; i++) bits[i] = 0; double bits13 = 0;
    double w12[4] = {0.4, 0.2, 0.2, 0.2};
    double w13[6] = {0.3, 0.15, 0.15, 0.15, 0.125, 0.125};
    uint64_t N = 0, ebtot = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r]; if (n <= 1) continue;
        ReadSigma rsv = rs[r]; int cfg = cfgs[r];
        if (M[4].reset_per_read) model_reset(&M[4]);
        uint32_t cstart = 0;
        while (cstart < n) {
            uint32_t cn = (n - cstart < CHUNK) ? (n - cstart) : CHUNK;
            Pred p = pred_init(s[cstart], rsv.sq, rsv.mean, rsv.stdq, cfg);
            int32_t vol=0, run=0, lastsign=0; int32_t rh[2]={0,0}; int prev_eb=0;
            for (uint32_t i = 1; i < cn; i++) {
                int32_t x = s[cstart+i]; int32_t ri = x - pred_round(&p);
                int32_t ri_sym = p.ar1 ? ri - ((p.prev_ri * p.ar1) >> 8) : ri;
                int e; uint32_t sym = sym_of(ri_sym, &e);
                int32_t a = ri < 0 ? -ri : ri;
                uint32_t base = ctx_of(&p);
                int vb4 = vol < (p.sq>>1) ? 0 : vol < p.sq ? 1 : vol < (p.sq*2) ? 2 : 3;
                int vb8 = (int)((int64_t)vol*8/(p.sq+1)); if(vb8>7)vb8=7;
                int32_t a2=rh[1]<0?-rh[1]:rh[1]; int p2b=a2<6?0:a2<12?1:a2<24?2:3;
                int rb=run<2?0:run<4?1:run<8?2:3;
                int peb=prev_eb>8?8:prev_eb;
                // coarse360 ctx
                int a9 = base / 120, rem = base % 120, lvb = rem / 20, rem2 = rem % 20, pab5 = rem2 / 4, rem3 = rem2 % 4, pv = rem3 / 2, s2 = rem3 % 2;
                int a5 = a9 < 4 ? a9 : 4; int pab3 = pab5 == 0 ? 0 : pab5 <= 2 ? 1 : 2;
                uint32_t c360 = ((((a5*6+lvb)*3+pab3)*2+pv)*2+s2);
                uint32_t c6 = base*4+vb4, c7 = base*4+p2b, c8 = base*4+rb, c9 = base*8+vb8, c10 = base*9+peb;
                double p0 = model_p(&M[0], base, sym);
                double p1 = model_p(&M[1], base, sym);
                double p2 = model_p(&M[2], base, sym);
                double p3 = model_p(&M[3], base, sym);
                double p4 = model_p(&M[4], base, sym);
                double p5 = model_p(&M[5], c360, sym);
                double p6 = model_p(&M[6], c6, sym);
                double p7 = model_p(&M[7], c7, sym);
                double p8 = model_p(&M[8], c8, sym);
                double p9 = model_p(&M[9], c9, sym);
                double p10 = model_p(&M[10], c10, sym);
                double p11 = 0.4*p0 + 0.2*p6 + 0.2*p7 + 0.2*p8;
                double p12 = w12[0]*p0 + w12[1]*p6 + w12[2]*p7 + w12[3]*p8;
                double p13 = w13[0]*p0 + w13[1]*p6 + w13[2]*p7 + w13[3]*p8 + w13[4]*p9 + w13[5]*p10;
                bits[0] -= log2(p0); bits[1] -= log2(p1); bits[2] -= log2(p2); bits[3] -= log2(p3);
                bits[4] -= log2(p4); bits[5] -= log2(p5); bits[6] -= log2(p6); bits[7] -= log2(p7);
                bits[8] -= log2(p8); bits[9] -= log2(p9); bits[10] -= log2(p10);
                bits[11] -= log2(p11); bits[12] -= log2(p12); bits13 -= log2(p13);
                // M13 cost tracked separately via bits[?] -- reuse bits[12]? no, add to ebtot? We'll use bits[12] for p12 and compute p13 into a separate accumulator below.
                // update weights (exponentiated gradient, eta=0.002)
                {
                    double eta = 0.002;
                    double r0 = p0/p12, r6 = p6/p12, r7 = p7/p12, r8 = p8/p12;
                    w12[0] *= exp(eta*(r0-1)); w12[1] *= exp(eta*(r6-1)); w12[2] *= exp(eta*(r7-1)); w12[3] *= exp(eta*(r8-1));
                    double sw = w12[0]+w12[1]+w12[2]+w12[3]; for (int k=0;k<4;k++) w12[k] /= sw;
                    double r9 = p9/p13, r10 = p10/p13;
                    w13[0] *= exp(eta*(r0-1)); w13[1] *= exp(eta*(r6-1)); w13[2] *= exp(eta*(r7-1)); w13[3] *= exp(eta*(r8-1)); w13[4] *= exp(eta*(r9-1)); w13[5] *= exp(eta*(r10-1));
                    double sw2 = w13[0]+w13[1]+w13[2]+w13[3]+w13[4]+w13[5]; for (int k=0;k<6;k++) w13[k] /= sw2;
                }
                // model updates
                model_update(&M[0], base, sym); model_update(&M[1], base, sym); model_update(&M[2], base, sym); model_update(&M[3], base, sym); model_update(&M[4], base, sym);
                model_update(&M[5], c360, sym); model_update(&M[6], c6, sym); model_update(&M[7], c7, sym); model_update(&M[8], c8, sym); model_update(&M[9], c9, sym); model_update(&M[10], c10, sym);
                ebtot += e; N++;
                pred_update(&p, x, ri);
                vol = (vol*7 + a) >> 3;
                rh[1] = rh[0]; rh[0] = ri;
                int sg = ri < 0 ? -1 : 1; if (sg == lastsign) run++; else { run = 1; lastsign = sg; }
                prev_eb = e;
            }
            cstart += cn;
        }
    }
    const char *names[NM] = {"adapt_base_a32_l4096","adapt_base_a8_l4096","adapt_base_a128_l4096","adapt_base_a32_l16384","adapt_base_perread_a32","adapt_coarse360_a32","adapt_vol4_a32","adapt_prev2_a32","adapt_signrun4_a32","adapt_vol8_a32","adapt_peb9_a32","mix_fixed_0_6_7_8","mix_adapt_0_6_7_8"};
    printf("corpus %s samples=%llu eb=%.5f\n", path, (unsigned long long)N, (double)ebtot/N);
    for (int i = 0; i < NM; i++) {
        double h = bits[i]/N;
        printf("%-28s H=%.5f total=%.5f\n", names[i], h, h + (double)ebtot/N);
        fflush(stdout);
    }
    { double h = bits13/N; printf("%-28s H=%.5f total=%.5f\n", "mix_adapt_0_6_7_8_9_10", h, h + (double)ebtot/N); }
    return 0;
}
