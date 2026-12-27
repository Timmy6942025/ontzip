// Generate causal features + SCM3 residual symbols for neural training on plasmid/chrom/signal_subset.
#include "pred.h"

#define NF 80
static inline float clipf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static void write_file(const char *path, const void *data, size_t bytes) {
    FILE *f = fopen(path, "wb"); if (!f) { perror(path); exit(1); }
    if (fwrite(data, 1, bytes, f) != bytes) { perror("write"); exit(1); }
    fclose(f);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/tmp/sig_frontier/plasmid.ontr";
    const char *prefix = argc > 2 ? argv[2] : "/tmp/sig_frontier/feat/tr";
    int r0 = argc > 3 ? atoi(argv[3]) : 0;
    int r1 = argc > 4 ? atoi(argv[4]) : 40;
    int stride = argc > 5 ? atoi(argv[5]) : 1;
    int sample_stride = argc > 6 ? atoi(argv[6]) : 1;
    const char *list_path = argc > 7 ? argv[7] : NULL;
    int phase = argc > 8 ? atoi(argv[8]) : 0;
    Corpus c = load_corpus(path);
    if (r1 > (int)c.n_reads) r1 = (int)c.n_reads;
    int read_list[4096]; int n_list = 0;
    if (list_path) {
        FILE *lf = fopen(list_path, "r"); if (!lf) { perror(list_path); return 1; }
        int v; while (fscanf(lf, "%d", &v) == 1 && n_list < 4096) read_list[n_list++] = v;
        fclose(lf);
    }
    // config selection (same as SCM3 analysis)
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
    free(counts); free(freq); free(log2t);
    // count samples
    size_t cap = 0;
    if (list_path) {
        for (int li = 0; li < n_list; li++) { int r = read_list[li]; if (r >= 0 && r < (int)c.n_reads) cap += c.lens[r] > 1 ? (c.lens[r] - 1 + sample_stride - 1) / sample_stride : 0; }
    } else {
        for (int r = r0; r < r1; r += stride) cap += c.lens[r] > 1 ? (c.lens[r] - 1 + sample_stride - 1) / sample_stride : 0;
    }
    _Float16 *feat = malloc(sizeof(_Float16) * cap * NF);
    uint8_t *sym = malloc(cap);
    uint8_t *psym = malloc(cap);
    uint8_t *eb = malloc(cap);
    uint16_t *ctx = malloc(sizeof(uint16_t) * cap);
    int16_t *res = malloc(sizeof(int16_t) * cap);
    size_t pos = 0;
    int n_iter = list_path ? n_list : ((r1 - r0 + stride - 1) / stride);
    for (int it = 0; it < n_iter; it++) {
        int r = list_path ? read_list[it] : (r0 + it * stride);
        if (r < 0 || r >= (int)c.n_reads) continue;
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        if (n <= 1) continue;
        ReadSigma rsv = rs[r]; int cfg = cfgs[r];
        uint32_t cstart = 0;
        while (cstart < n) {
            uint32_t cn = (n - cstart < CHUNK) ? (n - cstart) : CHUNK;
            Pred p = pred_init(s[cstart], rsv.sq, rsv.mean, rsv.stdq, cfg);
            int32_t r1h=0,r2h=0,r3h=0,r4h=0,r5h=0,r6h=0,r7h=0,r8h=0;
            int32_t x1h=s[cstart],x2h=s[cstart],x3h=s[cstart],x4h=s[cstart],x5h=s[cstart],x6h=s[cstart],x7h=s[cstart],x8h=s[cstart];
            int32_t vq=0,vf=0,vs=0;
            int32_t since=1000, runlen=0, lastsign=0;
            int64_t ema_fast=(int64_t)s[cstart]<<8, ema_slow=(int64_t)s[cstart]<<8;
            int32_t sumabs8=0, sumabs32=0, cnt32=0, big16=0, big48=0, sumsign8=0, max16=0;
            int32_t absbuf[16]; memset(absbuf,0,sizeof(absbuf)); int abi=0;
            uint8_t prev_sym=0; int prev_eb=0;
            int32_t sring[8] = {0,0,0,0,0,0,0,0}; int sp = 0;
            for (uint32_t i = 1; i < cn; i++) {
                int32_t x = s[cstart + i];
                int32_t pred = pred_round(&p);
                int32_t ri = x - pred;
                int32_t ri_sym = p.ar1 ? ri - ((p.prev_ri * p.ar1) >> 8) : ri;
                int e; uint32_t sy = sym_of(ri_sym, &e);
                if ((int)(i % sample_stride) == phase) {
                    float fbuf[NF]; float *f = fbuf;
                    double lvl = (double)(p.level >> 8);
                    double dn = ((lvl - p.mean) * 16.0 * p.inv_std) / 1048576.0;
                    int32_t a = ri < 0 ? -ri : ri;
                    int k = 0;
                    f[k++] = clipf((float)((lvl - p.mean) / 64.0), -8, 8);
                    f[k++] = clipf(p.prev / 64.0f, -8, 8);
                    f[k++] = (float)(log2(p.age + 1.0) / 6.0);
                    f[k++] = clipf(p.prev_ri / 64.0f, -8, 8);
                    f[k++] = p.T / 64.0f;
                    f[k++] = p.ramp / 32.0f;
                    f[k++] = p.km / 256.0f;
                    f[k++] = p.inv_std / 16384.0f;
                    f[k++] = p.sq / 64.0f;
                    f[k++] = rsv.stdq / 128.0f;
                    f[k++] = p.mean / 512.0f;
                    f[k++] = cfg / 16.0f;
                    f[k++] = p.ar1 / 32.0f;
                    f[k++] = clipf((float)(dn / 32.0), -2, 2);
                    f[k++] = (p.age == 0) ? 1.0f : 0.0f;
                    f[k++] = clipf(r1h / 64.0f, -8, 8);
                    f[k++] = clipf(r2h / 64.0f, -8, 8);
                    f[k++] = clipf(r3h / 64.0f, -8, 8);
                    f[k++] = clipf(r4h / 64.0f, -8, 8);
                    f[k++] = clipf(r5h / 64.0f, -8, 8);
                    f[k++] = clipf(r6h / 64.0f, -8, 8);
                    f[k++] = clipf(r7h / 64.0f, -8, 8);
                    f[k++] = clipf(r8h / 64.0f, -8, 8);
                    f[k++] = clipf((x1h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf((x2h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf((x3h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf((x4h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf((x5h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf((x6h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf((x7h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf((x8h - pred) / 64.0f, -8, 8);
                    f[k++] = clipf(vq / 64.0f, 0, 8);
                    f[k++] = clipf(vf / 64.0f, 0, 8);
                    f[k++] = clipf(vs / 64.0f, 0, 8);
                    f[k++] = clipf((float)vq / (p.sq + 1), 0, 4);
                    f[k++] = clipf((float)vf / (p.sq + 1), 0, 4);
                    f[k++] = clipf((float)vs / (p.sq + 1), 0, 4);
                    int32_t m4 = 0; int32_t arr4[4] = {r1h,r2h,r3h,r4h};
                    for (int j=0;j<4;j++){int32_t aa=arr4[j]<0?-arr4[j]:arr4[j]; if(aa>m4)m4=aa;}
                    f[k++] = clipf(m4 / 64.0f, 0, 8);
                    double ms = 0; int32_t arr8[8] = {r1h,r2h,r3h,r4h,r5h,r6h,r7h,r8h};
                    for (int j=0;j<8;j++) ms += (double)arr8[j]*arr8[j];
                    f[k++] = clipf((float)(sqrt(ms/8.0)/64.0), 0, 8);
                    f[k++] = clipf((r1h<0?-r1h:r1h) / 64.0f, 0, 8);
                    f[k++] = clipf((r1h-r2h) / 64.0f, -8, 8);
                    f[k++] = clipf((r1h*r2h) / 4096.0f, -8, 8);
                    f[k++] = clipf((r1h+r2h+r3h+r4h) / 256.0f, -8, 8);
                    f[k++] = runlen / 8.0f;
                    f[k++] = (float)(log2(since + 1.0) / 6.0);
                    f[k++] = lastsign < 0 ? 1.0f : 0.0f;
                    f[k++] = clipf(((float)(ema_fast >> 8) - pred) / 64.0f, -8, 8);
                    f[k++] = clipf(((float)(ema_slow >> 8) - pred) / 64.0f, -8, 8);
                    f[k++] = clipf(((float)((ema_fast - ema_slow) >> 8)) / 64.0f, -8, 8);
                    f[k++] = clipf(((float)((ema_slow >> 8) - p.mean)) / 64.0f, -8, 8);
                    f[k++] = clipf((x1h - x2h) / 64.0f, -8, 8);
                    f[k++] = clipf((x1h - 2*x2h + x3h) / 64.0f, -8, 8);
                    f[k++] = clipf((x1h - x2h - x3h + x4h) / 64.0f, -8, 8);
                    f[k++] = clipf((x1h - (float)(ema_slow >> 8)) / 64.0f, -8, 8);
                    // context components
                    int64_t d = (int64_t)(p.level >> 8) - p.mean; int64_t dn2 = (d * 16 * p.inv_std) >> 20;
                    int64_t dc = dn2 < -32 ? -32 : dn2 > 31 ? 31 : dn2;
                    uint32_t lvb = S2_LV_TAB[(dc + 32) & 63];
                    uint32_t agb = p.age<1?0:p.age<2?1:p.age<3?2:p.age<4?3:p.age<8?4:p.age<16?5:p.age<32?6:p.age<64?7:8;
                    int32_t ap = p.prev<0?-p.prev:p.prev; uint32_t pab = ap<6?0:ap<12?1:ap<24?2:ap<48?3:4;
                    f[k++] = lvb / 6.0f;
                    f[k++] = agb / 9.0f;
                    f[k++] = pab / 5.0f;
                    f[k++] = p.prev < 0 ? 1.0f : 0.0f;
                    f[k++] = p.sq < 54 ? 1.0f : 0.0f;
                    f[k++] = (i & 3) == 0 ? 1.0f : 0.0f;
                    f[k++] = (i & 3) == 1 ? 1.0f : 0.0f;
                    f[k++] = (i & 3) == 2 ? 1.0f : 0.0f;
                    f[k++] = (i & 3) == 3 ? 1.0f : 0.0f;
                    f[k++] = clipf(sumabs8 / 512.0f, 0, 8);
                    f[k++] = clipf((cnt32 ? (float)sumabs32 / cnt32 : 0.0f) / 64.0f, 0, 8);
                    f[k++] = big16 / 16.0f;
                    f[k++] = big48 / 16.0f;
                    f[k++] = sumsign8 / 8.0f;
                    f[k++] = clipf(max16 / 128.0f, 0, 8);
                    double ms16 = 0; for (int j=0;j<16;j++) ms16 += (double)absbuf[j]*absbuf[j];
                    f[k++] = clipf((float)(sqrt(ms16/16.0)/64.0), 0, 8);
                    f[k++] = clipf((float)(sqrt(ms16/16.0)/(p.sq+1)), 0, 4);
                    f[k++] = prev_sym / 144.0f;
                    f[k++] = prev_eb / 8.0f;
                    f[k++] = clipf((r1h<0?-r1h:r1h) / 128.0f, 0, 8);
                    f[k++] = clipf((r2h<0?-r2h:r2h) / 128.0f, 0, 8);
                    f[k++] = clipf((r3h<0?-r3h:r3h) / 128.0f, 0, 8);
                    f[k++] = clipf((r4h<0?-r4h:r4h) / 128.0f, 0, 8);
                    f[k++] = clipf((r1h + r2h) / 128.0f, -8, 8);
                    f[k++] = clipf((x1h - x2h + x3h - x4h) / 64.0f, -8, 8);
                    f[k++] = clipf(((x1h + x2h + x3h + x4h + x5h + x6h + x7h + x8h) / 8.0f - pred) / 64.0f, -8, 8);
                    if (k != NF) { fprintf(stderr, "feature count mismatch %d != %d\n", k, NF); return 1; }
                    for (int q=0;q<NF;q++) feat[pos*NF+q] = (_Float16)fbuf[q];
                    sym[pos] = (uint8_t)sy;
                    psym[pos] = prev_sym;
                    eb[pos] = (uint8_t)e;
                    ctx[pos] = (uint16_t)ctx_of(&p);
                    res[pos] = (int16_t)ri;
                    pos++;
                }
                // update state
                pred_update(&p, x, ri);
                int32_t a = ri < 0 ? -ri : ri;
                vq = (vq * 9 + a * 4 + 5) / 10;
                vf = (vf * 3 + a + 2) / 4;
                vs = (vs * 31 + a + 16) / 32;
                if (a > 48) since = 0; else if (since < 1000) since++;
                int32_t sg = ri < 0 ? -1 : 1;
                if (sg == lastsign) runlen++; else { runlen = 1; lastsign = sg; }
                r8h=r7h; r7h=r6h; r6h=r5h; r5h=r4h; r4h=r3h; r3h=r2h; r2h=r1h; r1h=ri;
                x8h=x7h; x7h=x6h; x6h=x5h; x5h=x4h; x4h=x3h; x3h=x2h; x2h=x1h; x1h=x;
                ema_fast += (((int64_t)x<<8) - ema_fast) >> 2;
                ema_slow += (((int64_t)x<<8) - ema_slow) >> 6;
                sumabs8 += a - absbuf[abi]; absbuf[abi] = a; abi = (abi + 1) & 15;
                // recompute sumabs8 over last 8 (simple: maintain ring of 16; use last 8 entries)
                {
                    int32_t s8=0; for (int j=0;j<8;j++){ int idx=(abi-1-j)&15; s8+=absbuf[idx]; }
                    sumabs8=s8;
                    int32_t s32=0; for (int j=0;j<16;j++) s32+=absbuf[j];
                    sumabs32 = s32; cnt32 = 16;
                    int32_t b16=0,b48=0,mx=0; for (int j=0;j<16;j++){int32_t v=absbuf[j]; if(v>24)b16++; if(v>48)b48++; if(v>mx)mx=v;}
                    big16=b16; big48=b48; max16=mx;
                }
                // sumsign8 over last 8 residuals: maintain simple ring
                {
                    sring[sp] = ri < 0 ? -1 : 1; sp = (sp + 1) & 7;
                    int32_t ss=0; for (int j=0;j<8;j++) ss += sring[j];
                    sumsign8 = ss;
                }
                prev_sym = (uint8_t)sy; prev_eb = e;
            }
            cstart += cn;
        }
    }
    char fn[512];
    snprintf(fn, sizeof(fn), "%s_feat.bin", prefix); write_file(fn, feat, sizeof(_Float16) * pos * NF);
    snprintf(fn, sizeof(fn), "%s_sym.bin", prefix); write_file(fn, sym, pos);
    snprintf(fn, sizeof(fn), "%s_psym.bin", prefix); write_file(fn, psym, pos);
    snprintf(fn, sizeof(fn), "%s_eb.bin", prefix); write_file(fn, eb, pos);
    snprintf(fn, sizeof(fn), "%s_ctx.bin", prefix); write_file(fn, ctx, sizeof(uint16_t) * pos);
    snprintf(fn, sizeof(fn), "%s_res.bin", prefix); write_file(fn, res, sizeof(int16_t) * pos);
    snprintf(fn, sizeof(fn), "%s_cfg.bin", prefix); write_file(fn, cfgs, c.n_reads);
    printf("wrote %zu samples x %d features to %s_*.bin (reads %d..%d stride %d sample_stride %d)\n", pos, NF, prefix, r0, r1, stride, sample_stride);
    return 0;
}
