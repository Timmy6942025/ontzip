// Held-out (within-block train/val split) conditional entropy for context variants.
#include "pred.h"

#define NVAR 10
static const char *var_names[NVAR] = {
 "base1080", "vol4", "prev2_4", "signrun4", "vol4_prev2_4", "vol4_prev2_4_signrun4",
 "vol8", "peb9", "signrun8", "prev2_8"
};
static const int var_nctx[NVAR] = {
 NCTX, NCTX*4, NCTX*4, NCTX*4, NCTX*16, NCTX*64,
 NCTX*8, NCTX*9, NCTX*8, NCTX*8
};
static uint32_t *trc[NVAR], *vac[NVAR];

static inline uint32_t ctx_var(int v,const Pred *p,int32_t vol,int32_t prev2,int32_t run,int prev_eb){
    int64_t d=(int64_t)(p->level>>8)-p->mean; int64_t dn=(d*16*p->inv_std)>>20;
    int64_t dc=dn<-32?-32:dn>31?31:dn; uint32_t lvb=S2_LV_TAB[(dc+32)&63];
    uint32_t agb=p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<8?4:p->age<16?5:p->age<32?6:p->age<64?7:8;
    int32_t a=p->prev<0?-p->prev:p->prev; uint32_t pab=a<6?0:a<12?1:a<24?2:a<48?3:4;
    uint32_t pv=p->prev<0?1:0; uint32_t s2=p->sq<54?0:1;
    uint32_t base=((((agb*6+lvb)*5+pab)*2+pv)*2+s2);
    int vb4 = vol < (p->sq>>1) ? 0 : vol < p->sq ? 1 : vol < (p->sq*2) ? 2 : 3;
    int vb8 = (int)((int64_t)vol*8/(p->sq+1)); if(vb8>7)vb8=7;
    int32_t a2=prev2<0?-prev2:prev2;
    int p2b=a2<6?0:a2<12?1:a2<24?2:3;
    int p2b8=a2<4?0:a2<8?1:a2<12?2:a2<18?3:a2<24?4:a2<36?5:a2<48?6:7;
    int rb=run<2?0:run<4?1:run<8?2:3;
    int rb8=run<2?0:run<3?1:run<4?2:run<6?3:run<8?4:run<12?5:run<16?6:7;
    int peb=prev_eb>8?8:prev_eb;
    switch(v){
        case 0: return base;
        case 1: return base*4+vb4;
        case 2: return base*4+p2b;
        case 3: return base*4+rb;
        case 4: return (base*4+vb4)*4+p2b;
        case 5: return ((base*4+vb4)*4+p2b)*4+rb;
        case 6: return base*8+vb8;
        case 7: return base*9+peb;
        case 8: return base*8+rb8;
        case 9: return base*8+p2b8;
    }
    return base;
}

int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/tmp/sig_frontier/plasmid.ontr";
    Corpus c=load_corpus(path);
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
    for(int v=0;v<NVAR;v++){ trc[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t)); vac[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t)); }
    // global symbol prior from all train counts (base variant)
    uint64_t gtot=0; double gprior[NSYM];
    // We'll accumulate per-block and evaluate; use global prior computed from all data first pass? Simpler: use uniform-ish prior from base train counts accumulated globally.
    // First pass: collect train counts globally for prior (base variant) and per-block? We'll do per-block with prior from global base train counts computed in a pre-pass.
    // Pre-pass: base train counts (first half of each read) globally.
    uint32_t *gbase=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    for(uint64_t r=0;r<c.n_reads;r++){
        const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        ReadSigma rsv=rs[r]; int cfg=cfgs[r];
        uint32_t cstart=0;
        while(cstart<n){
            uint32_t cn=(n-cstart<CHUNK)?(n-cstart):CHUNK;
            Pred p=pred_init(s[cstart],rsv.sq,rsv.mean,rsv.stdq,cfg);
            for(uint32_t i=1;i<cn;i++){
                if(i*2 < cn){ // first half train
                    int32_t x=s[cstart+i]; int32_t ri=x-pred_round(&p);
                    int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
                    int e; uint32_t sym=sym_of(ri_sym,&e);
                    uint32_t ctx=ctx_of(&p);
                    gbase[(size_t)ctx*NSYM+sym]++;
                }
                int32_t x=s[cstart+i]; int32_t ri=x-pred_round(&p);
                pred_update(&p,x,ri);
            }
            cstart+=cn;
        }
    }
    for(int s=0;s<NSYM;s++){uint64_t t=0;for(int cc=0;cc<NCTX;cc++)t+=gbase[(size_t)cc*NSYM+s];gprior[s]=(double)t;gtot+=t;}
    for(int s=0;s<NSYM;s++)gprior[s]=(gprior[s]+0.5)/(gtot+0.5*NSYM);
    free(gbase);
    double val_bits[NVAR]; for(int v=0;v<NVAR;v++) val_bits[v]=0;
    uint64_t Nval=0, ebtot=0;
    uint64_t r0=0;
    while(r0<c.n_reads){
        uint64_t cur=16; uint64_t r1=r0;
        while(r1<c.n_reads){
            uint64_t rec=54+(uint64_t)c.lens[r1]*2;
            if(r1>r0 && cur+rec>51782132ULL) break;
            cur+=rec; r1++;
            if(cur>=8388608ULL) break;
        }
        for(int v=0;v<NVAR;v++){ memset(trc[v],0,(size_t)var_nctx[v]*NSYM*sizeof(uint32_t)); memset(vac[v],0,(size_t)var_nctx[v]*NSYM*sizeof(uint32_t)); }
        for(uint64_t r=r0;r<r1;r++){
            const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
            ReadSigma rsv=rs[r]; int cfg=cfgs[r];
            uint32_t cstart=0;
            while(cstart<n){
                uint32_t cn=(n-cstart<CHUNK)?(n-cstart):CHUNK;
                Pred p=pred_init(s[cstart],rsv.sq,rsv.mean,rsv.stdq,cfg);
                int32_t vol=0,run=0,lastsign=0; int32_t rh[2]={0,0}; int prev_eb=0;
                for(uint32_t i=1;i<cn;i++){
                    int32_t x=s[cstart+i]; int32_t ri=x-pred_round(&p);
                    int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
                    int e; uint32_t sym=sym_of(ri_sym,&e);
                    int32_t a=ri<0?-ri:ri;
                    int is_val = (i*2 >= cn);
                    for(int v=0;v<NVAR;v++){
                        uint32_t idx=ctx_var(v,&p,vol,rh[1],run,prev_eb);
                        if(is_val) vac[v][(size_t)idx*NSYM+sym]++; else trc[v][(size_t)idx*NSYM+sym]++;
                    }
                    if(is_val){ ebtot+=e; Nval++; }
                    pred_update(&p,x,ri);
                    vol=(vol*7+a)>>3;
                    rh[1]=rh[0]; rh[0]=ri;
                    int sg=ri<0?-1:1; if(sg==lastsign)run++; else {run=1;lastsign=sg;}
                    prev_eb=e;
                }
                cstart+=cn;
            }
        }
        // evaluate each variant with backoff to base train distribution of same block (or global prior)
        // prior for variant v: block's base1080 train counts aggregated over contexts? Use global gprior for simplicity, plus alpha sweep.
        for(int v=0;v<NVAR;v++){
            double best=1e9;
            int alphas[6]={1,4,16,64,256,1024};
            for(int ai=0;ai<6;ai++){
                int alpha=alphas[ai]; double bits=0;
                for(int cc=0;cc<var_nctx[v];cc++){
                    const uint32_t *tc=trc[v]+(size_t)cc*NSYM; const uint32_t *vc=vac[v]+(size_t)cc*NSYM;
                    uint64_t tot=0; for(int s=0;s<NSYM;s++)tot+=tc[s];
                    for(int s=0;s<NSYM;s++) if(vc[s]){ double pp=(tc[s]+alpha*gprior[s])/(tot+alpha); if(pp<1e-12)pp=1e-12; bits+=vc[s]*(-log2(pp)); }
                }
                if(bits<best)best=bits;
            }
            val_bits[v]+=best;
        }
        r0=r1;
    }
    printf("corpus %s val_samples=%llu eb=%.5f\n",path,(unsigned long long)Nval,(double)ebtot/Nval);
    for(int v=0;v<NVAR;v++){
        double ce=val_bits[v]/Nval;
        printf("%-28s nctx=%7d valCE=%.5f total=%.5f d_vs_base=%+.5f\n",var_names[v],var_nctx[v],ce,ce+(double)ebtot/Nval,ce+(double)ebtot/Nval-(val_bits[0]/Nval+(double)ebtot/Nval));
        fflush(stdout);
    }
    return 0;
}
