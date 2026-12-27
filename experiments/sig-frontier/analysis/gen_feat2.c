#include "feat.h"
static void write_file(const char *path, const void *data, size_t bytes) {
    FILE *f = fopen(path, "wb"); if (!f) { perror(path); exit(1); }
    if (fwrite(data, 1, bytes, f) != bytes) { perror("write"); exit(1); }
    fclose(f);
}
int main(int argc, char **argv) {
    const char *path = argv[1]; const char *prefix = argv[2];
    const char *list_path = argv[3]; int stride = atoi(argv[4]); int phase = atoi(argv[5]);
    Corpus c = load_corpus(path);
    int read_list[4096]; int n_list = 0;
    FILE *lf = fopen(list_path, "r"); int v; while (fscanf(lf, "%d", &v) == 1 && n_list < 4096) read_list[n_list++] = v; fclose(lf);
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
    size_t cap=0;
    for(int li=0;li<n_list;li++){int r=read_list[li]; cap += c.lens[r]>1 ? (c.lens[r]-1+stride-1)/stride : 0;}
    _Float16 *feat=malloc(sizeof(_Float16)*cap*NF);
    uint8_t *sym=malloc(cap), *psym=malloc(cap), *eb=malloc(cap);
    uint16_t *ctx=malloc(sizeof(uint16_t)*cap);
    int16_t *res=malloc(sizeof(int16_t)*cap);
    size_t pos=0;
    for(int li=0;li<n_list;li++){
        int r=read_list[li]; const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        ReadSigma rsv=rs[r]; int cfg=cfgs[r];
        uint32_t cstart=0;
        while(cstart<n){
            uint32_t cn=(n-cstart<CHUNK)?(n-cstart):CHUNK;
            Pred p=pred_init(s[cstart],rsv.sq,rsv.mean,rsv.stdq,cfg);
            FState st; fstate_init(&st, s[cstart]);
            for(uint32_t i=1;i<cn;i++){
                int32_t x=s[cstart+i]; int32_t ri=x-pred_round(&p);
                int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
                int e; uint32_t sy=sym_of(ri_sym,&e);
                if((int)(i%stride)==phase){
                    float fbuf[NF]; feat_compute(&st,&p,cfg,rsv,i,fbuf);
                    for(int q=0;q<NF;q++) feat[pos*NF+q]=(_Float16)fbuf[q];
                    sym[pos]=(uint8_t)sy; psym[pos]=st.prev_sym; eb[pos]=(uint8_t)e;
                    ctx[pos]=(uint16_t)ctx_of(&p); res[pos]=(int16_t)ri; pos++;
                }
                pred_update(&p,x,ri);
                fstate_update(&st,x,ri,e,sy);
            }
            cstart+=cn;
        }
    }
    char fn[512];
    snprintf(fn,sizeof(fn),"%s_feat.bin",prefix); write_file(fn,feat,sizeof(_Float16)*pos*NF);
    snprintf(fn,sizeof(fn),"%s_sym.bin",prefix); write_file(fn,sym,pos);
    snprintf(fn,sizeof(fn),"%s_psym.bin",prefix); write_file(fn,psym,pos);
    snprintf(fn,sizeof(fn),"%s_eb.bin",prefix); write_file(fn,eb,pos);
    snprintf(fn,sizeof(fn),"%s_ctx.bin",prefix); write_file(fn,ctx,sizeof(uint16_t)*pos);
    snprintf(fn,sizeof(fn),"%s_res.bin",prefix); write_file(fn,res,sizeof(int16_t)*pos);
    printf("wrote %zu samples\n",pos);
    return 0;
}
