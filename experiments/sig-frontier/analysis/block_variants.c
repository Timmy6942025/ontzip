// Per-block entropy for richer context variants (SCM3 predictor, container-like blocks).
#include "pred.h"

#define NVAR 12
static const char *var_names[NVAR] = {
 "base1080", "vol4", "prev2_4", "signrun4", "vol4_prev2_4", "vol4_prev2_4_signrun4",
 "peb9", "vol8", "lmean", "pab8", "age12", "vol4_prev2_4_signrun4_lmean"
};
static const int var_nctx[NVAR] = {
 NCTX, NCTX*4, NCTX*4, NCTX*4, NCTX*16, NCTX*64,
 NCTX*9, NCTX*8, NCTX, 9*6*8*2*2, 12*6*5*2*2, NCTX*64
};
static uint32_t *cnt[NVAR];

static inline uint32_t ctx_var(int v,const Pred *p,int32_t vol,int32_t prev2,int32_t run,int prev_eb,int64_t ema_mean,uint32_t i){
    int64_t d=(int64_t)(p->level>>8)-p->mean; int64_t dn=(d*16*p->inv_std)>>20;
    int64_t dc=dn<-32?-32:dn>31?31:dn; uint32_t lvb=S2_LV_TAB[(dc+32)&63];
    uint32_t agb=p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<8?4:p->age<16?5:p->age<32?6:p->age<64?7:8;
    int32_t a=p->prev<0?-p->prev:p->prev; uint32_t pab=a<6?0:a<12?1:a<24?2:a<48?3:4;
    uint32_t pv=p->prev<0?1:0; uint32_t s2=p->sq<54?0:1;
    uint32_t base=((((agb*6+lvb)*5+pab)*2+pv)*2+s2);
    int vb4 = vol < (p->sq>>1) ? 0 : vol < p->sq ? 1 : vol < (p->sq*2) ? 2 : 3;
    int vb8 = (int)((int64_t)vol*8/(p->sq+1)); if(vb8>7)vb8=7;
    int32_t a2=prev2<0?-prev2:prev2; int p2b=a2<6?0:a2<12?1:a2<24?2:3;
    int rb=run<2?0:run<4?1:run<8?2:3;
    int peb=prev_eb>8?8:prev_eb;
    switch(v){
        case 0: return base;
        case 1: return base*4+vb4;
        case 2: return base*4+p2b;
        case 3: return base*4+rb;
        case 4: return (base*4+vb4)*4+p2b;
        case 5: return ((base*4+vb4)*4+p2b)*4+rb;
        case 6: return base*9+peb;
        case 7: return base*8+vb8;
        case 8: {
            int64_t dl=(int64_t)(p->level>>8)-ema_mean; int64_t dn2=(dl*16*p->inv_std)>>20;
            int64_t dc2=dn2<-32?-32:dn2>31?31:dn2; uint32_t lvb2=S2_LV_TAB[(dc2+32)&63];
            return ((((agb*6+lvb2)*5+pab)*2+pv)*2+s2);
        }
        case 9: { uint32_t p8=a<4?0:a<8?1:a<12?2:a<18?3:a<24?4:a<36?5:a<48?6:7; return ((((agb*6+lvb)*8+p8)*2+pv)*2+s2); }
        case 10: { uint32_t ag12=p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<6?4:p->age<8?5:p->age<12?6:p->age<16?7:p->age<24?8:p->age<32?9:p->age<64?10:11;
                  return ((((ag12*6+lvb)*5+pab)*2+pv)*2+s2); }
        case 11: {
            int64_t dl=(int64_t)(p->level>>8)-ema_mean; int64_t dn2=(dl*16*p->inv_std)>>20;
            int64_t dc2=dn2<-32?-32:dn2>31?31:dn2; uint32_t lvb2=S2_LV_TAB[(dc2+32)&63];
            uint32_t bl=((((agb*6+lvb2)*5+pab)*2+pv)*2+s2);
            return ((bl*4+vb4)*4+p2b)*4+rb;
        }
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
    for(int v=0;v<NVAR;v++) cnt[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t));
    double bits[NVAR]; uint64_t Ntot=0, ebtot=0;
    for(int v=0;v<NVAR;v++) bits[v]=0;
    uint64_t r0=0; int blk=0;
    while(r0<c.n_reads){
        uint64_t cur=16; uint64_t r1=r0;
        while(r1<c.n_reads){
            uint64_t rec=54+(uint64_t)c.lens[r1]*2;
            if(r1>r0 && cur+rec>51782132ULL) break;
            cur+=rec; r1++;
            if(cur>=8388608ULL) break;
        }
        for(int v=0;v<NVAR;v++) memset(cnt[v],0,(size_t)var_nctx[v]*NSYM*sizeof(uint32_t));
        uint64_t eb=0, N=0;
        for(uint64_t r=r0;r<r1;r++){
            const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
            ReadSigma rsv=rs[r]; int cfg=cfgs[r];
            uint32_t cstart=0;
            while(cstart<n){
                uint32_t cn=(n-cstart<CHUNK)?(n-cstart):CHUNK;
                Pred p=pred_init(s[cstart],rsv.sq,rsv.mean,rsv.stdq,cfg);
                int32_t vol=0,run=0,lastsign=0; int32_t rh[2]={0,0}; int prev_eb=0;
                int64_t ema_mean=(int64_t)s[cstart]<<8;
                for(uint32_t i=1;i<cn;i++){
                    int32_t x=s[cstart+i]; int32_t ri=x-pred_round(&p);
                    int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
                    int e; uint32_t sym=sym_of(ri_sym,&e);
                    int32_t a=ri<0?-ri:ri;
                    for(int v=0;v<NVAR;v++){
                        uint32_t idx=ctx_var(v,&p,vol,rh[1],run,prev_eb,ema_mean>>8,i);
                        cnt[v][(size_t)idx*NSYM+sym]++;
                    }
                    eb+=e; N++;
                    pred_update(&p,x,ri);
                    vol=(vol*7+a)>>3;
                    rh[1]=rh[0]; rh[0]=ri;
                    int sg=ri<0?-1:1; if(sg==lastsign)run++; else {run=1;lastsign=sg;}
                    prev_eb=e;
                    ema_mean += (((int64_t)x<<8)-ema_mean)>>5;
                }
                cstart+=cn;
            }
        }
        for(int v=0;v<NVAR;v++){
            double b=0;
            for(int cc=0;cc<var_nctx[v];cc++){
                const uint32_t *ccnt=cnt[v]+(size_t)cc*NSYM; uint64_t tot=0;
                for(int s=0;s<NSYM;s++)tot+=ccnt[s];
                if(!tot)continue;
                for(int s=0;s<NSYM;s++)if(ccnt[s]){double pp=(double)ccnt[s]/tot;b-=ccnt[s]*log2(pp);}
            }
            bits[v]+=b;
        }
        Ntot+=N; ebtot+=eb; blk++; r0=r1;
    }
    printf("corpus %s samples=%llu blocks=%d eb=%.5f\n",path,(unsigned long long)Ntot,blk,(double)ebtot/Ntot);
    for(int v=0;v<NVAR;v++){
        double h=bits[v]/Ntot;
        printf("%-28s nctx=%7d H=%.5f total=%.5f d_vs_base=%+.5f\n",var_names[v],var_nctx[v],h,h+(double)ebtot/Ntot,h+(double)ebtot/Ntot-(bits[0]/Ntot+(double)ebtot/Ntot));
        fflush(stdout);
    }
    return 0;
}
