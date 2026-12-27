// Signal frontier analysis: SCM3 predictor residuals, context variants, symbolization loss.
#include "common.h"
#include "s2_consts.h"

#define NCTX 1080
#define NSYM 144
#define NCFG 16
#define SUB 32768
#define CHUNK 1048576

static uint64_t isqrt64(uint64_t v) { if (!v) return 0; uint64_t x=v,y=(x+1)/2; while(y<x){x=y;y=(x+v/x)/2;} return x; }
typedef struct { uint8_t sq; int32_t mean; uint16_t stdq; } ReadSigma;
static ReadSigma read_sigma(const int16_t *s, uint32_t n) {
    int64_t sum=0,sum2=0;
    for (uint32_t i=0;i<n;i++){int64_t v=s[i];sum+=v;sum2+=v*v;}
    int64_t mean_i=sum/n; int32_t mean32=(int32_t)(mean_i<-32768?-32768:mean_i>32767?32767:mean_i);
    int64_t var=sum2/n-mean_i*mean_i; if(var<1)var=1;
    uint64_t sd=isqrt64((uint64_t)var); uint16_t stdq=(uint16_t)(sd<1?1:sd>65535?65535:sd);
    uint32_t hist[1024]; memset(hist,0,sizeof(hist)); uint32_t total_d2=0;
    if(n>=3){uint64_t span=n-2,step=span>8192?span/8192:1;
        for(uint64_t j=2;j<n;j+=step){int32_t d2=(int32_t)s[j]-2*(int32_t)s[j-1]+(int32_t)s[j-2];int32_t a=d2<0?-d2:d2;hist[a>1023?1023:a]++;total_d2++;}}
    uint32_t med=0;
    if(total_d2){uint32_t half=(total_d2+1)/2,cum=0;for(uint32_t b=0;b<1024;b++){cum+=hist[b];if(cum>=half){med=b;break;}}}
    uint32_t sq0=(med*2421+500)/1000; uint8_t sq=(uint8_t)(sq0<1?1:sq0>255?255:sq0);
    ReadSigma r={sq,mean32,stdq}; return r;
}
typedef struct { int32_t level, prev; uint32_t age; int32_t prev_ri, T, ramp, inv_ramp, km, inv_std, sq, mean, k0m, ar1, rst; } Pred;
static Pred pred_init(int32_t first,int32_t sq,int32_t mean,int32_t stdq,int cfg){
    int32_t tm=S2_CFG_TM[cfg], rm=S2_CFG_RM[cfg], beta=S2_CFG_BETA[cfg];
    int32_t t0=(sq*99+80)/160; int32_t T=(t0*tm+128)>>8;
    int32_t r0=(sq*3+5)/10; int32_t r1=(r0*rm+128)>>8; int32_t ramp=r1<1?1:r1; int32_t inv_ramp=32768/ramp;
    int32_t km0=256+beta*(sq-48); int32_t km=km0<128?128:km0>512?512:km0;
    Pred p={first<<8,0,0,0,T,ramp,inv_ramp,km,1048576/stdq,sq,mean,S2_CFG_K0M[cfg],S2_CFG_AR1[cfg],S2_CFG_RST[cfg]};
    return p;
}
static inline int32_t pred_round(const Pred *p){int32_t q=p->level>>8,f=p->level&255;return q+(f>128?1:0);}
static inline int32_t k0b_of(uint32_t age,int32_t km,int32_t k0m){
    uint64_t ag=age<63?age:63; uint64_t g=S2_GAINS[ag]; int32_t k0a=(int32_t)(g&4294967295ULL);
    int32_t k0=(int32_t)(((int64_t)k0a*km)>>8); return (int32_t)(((int64_t)k0*k0m)>>8);
}
static inline void pred_update(Pred *p,int32_t x,int32_t ri){
    int32_t a=ri<0?-ri:ri; int32_t t_lo=p->T-p->ramp,t_hi=p->T+p->ramp;
    int32_t w0=(int32_t)(((int64_t)(a-t_lo)*p->inv_ramp)>>8); int32_t w1=a<=t_lo?0:w0; int32_t w=a>=t_hi?256:w1;
    int32_t k0b=k0b_of(p->age,p->km,p->k0m);
    int32_t lvl_u=p->level+(int32_t)(((int64_t)ri*k0b)>>8);
    int32_t level=lvl_u+(int32_t)(((int64_t)w*(((int64_t)x<<8)-lvl_u)>>8));
    int reset=w>p->rst; p->level=level; p->prev=ri; p->prev_ri=ri; p->age=reset?0:p->age+1;
}
static inline uint32_t ctx_of(const Pred *p){
    int64_t d=(int64_t)(p->level>>8)-p->mean; int64_t dn=(d*16*p->inv_std)>>20;
    int64_t dc=dn<-32?-32:dn>31?31:dn; uint32_t lvb=S2_LV_TAB[(dc+32)&63];
    uint32_t agb=p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<8?4:p->age<16?5:p->age<32?6:p->age<64?7:8;
    int32_t a=p->prev<0?-p->prev:p->prev; uint32_t pab=a<6?0:a<12?1:a<24?2:a<48?3:4;
    uint32_t pv=p->prev<0?1:0; uint32_t s2=p->sq<54?0:1;
    return ((((agb*6+lvb)*5+pab)*2+pv)*2+s2);
}
static inline uint32_t sym_of(int32_t ri,int *eb_o){
    int32_t a=ri<0?-ri:ri; uint32_t neg=ri<0?1:0;
    if(a<=3){*eb_o=0;if(a==0)return 0;return 1+(uint32_t)(a-1)*2+neg;}
    if(a<28){*eb_o=1;return 7+(uint32_t)(a-4)/2*2+neg;}
    if(a<60){*eb_o=2;return 31+(uint32_t)(a-28)/4*2+neg;}
    if(a<124){*eb_o=3;return 47+(uint32_t)(a-60)/8*2+neg;}
    if(a<252){*eb_o=4;return 63+(uint32_t)(a-124)/16*2+neg;}
    if(a<508){*eb_o=5;return 79+(uint32_t)(a-252)/32*2+neg;}
    if(a<1020){*eb_o=6;return 95+(uint32_t)(a-508)/64*2+neg;}
    if(a<2044){*eb_o=7;return 111+(uint32_t)(a-1020)/128*2+neg;}
    if(a<4092){*eb_o=8;return 127+(uint32_t)(a-2044)/256*2+neg;}
    *eb_o=32;return 143;
}
// Fine symbolization: exact for |r|<=63 (127 syms), width 2 up to 127, width 4 up to 255, width 8 up to 511, width 16 up to 1023, width 32 up to 2047, width 64 up to 4095, escape.
static inline uint32_t sym_fine(int32_t ri,int *eb_o){
    int32_t a=ri<0?-ri:ri; uint32_t neg=ri<0?1:0;
    if(a<=63){*eb_o=0;if(a==0)return 0;return 1+(uint32_t)(a-1)*2+neg;}
    if(a<128){*eb_o=1;return 127+(uint32_t)(a-64)/2*2+neg;}
    if(a<256){*eb_o=2;return 191+(uint32_t)(a-128)/4*2+neg;}
    if(a<512){*eb_o=3;return 255+(uint32_t)(a-256)/8*2+neg;}
    if(a<1024){*eb_o=4;return 319+(uint32_t)(a-512)/16*2+neg;}
    if(a<2048){*eb_o=5;return 383+(uint32_t)(a-1024)/32*2+neg;}
    if(a<4096){*eb_o=6;return 447+(uint32_t)(a-2048)/64*2+neg;}
    *eb_o=32;return 511;
}
// Exact residual symbol: |r|<=255 exact (511 syms), else escape.
static inline uint32_t sym_exact(int32_t ri,int *eb_o){
    if(ri>=-255 && ri<=255){*eb_o=0;return (uint32_t)(ri+255);}
    *eb_o=32;return 511;
}
static inline uint16_t log2_fix(uint32_t f){
    if(f<=1)return 0; uint32_t b=0,v=f; while((1u<<(b+1))<=v)b++;
    uint32_t mant=b<=8?(v<<(8-b))-256:(v>>(b-8))-256;
    return (uint16_t)(b*256+S2_LOG2_MANT[mant&255]);
}
static void normalize(const uint32_t *counts,int nctx,int nsym,uint16_t *freq){
    uint32_t f[1024]; uint64_t rem[1024];
    for(int c=0;c<nctx;c++){
        const uint32_t *cnt=counts+(size_t)c*nsym; uint64_t total=0; uint32_t nz=0;
        for(int s=0;s<nsym;s++)if(cnt[s]){total+=cnt[s];nz++;}
        if(!total){for(int s=0;s<nsym;s++)freq[(size_t)c*nsym+s]=0;continue;}
        uint64_t R=8192-nz,sum=0;
        for(int s=0;s<nsym;s++){
            if(cnt[s]){uint64_t prod=(uint64_t)cnt[s]*R;uint64_t fl=prod/total;rem[s]=prod-fl*total;f[s]=(uint32_t)(1+fl);sum+=f[s];}
            else{f[s]=0;rem[s]=0;}
        }
        uint64_t left=8192-sum;
        for(uint64_t k=0;k<left;k++){
            int best=-1;uint64_t bv=0;
            for(int s=0;s<nsym;s++)if(cnt[s]&&rem[s]>bv){bv=rem[s];best=s;}
            if(best<0)break; f[best]++; rem[best]=0;
        }
        for(int s=0;s<nsym;s++)freq[(size_t)c*nsym+s]=(uint16_t)f[s];
    }
}
static uint64_t eval_cfg(const int16_t *s,uint32_t n,ReadSigma rs,int cfg,const uint16_t *freq,const uint16_t *log2t){
    Pred p=pred_init(s[0],rs.sq,rs.mean,rs.stdq,cfg); uint64_t cost=0;
    for(uint32_t i=1;i<n;i++){
        int32_t x=s[i]; int32_t ri=x-pred_round(&p);
        int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
        uint32_t ctx=ctx_of(&p); int eb; uint32_t sym=sym_of(ri_sym,&eb);
        uint16_t fv=freq[(size_t)ctx*NSYM+sym];
        if(!fv)cost+=20*256; else cost+=(13*256-log2t[fv]);
        cost+=(uint64_t)eb*256;
        pred_update(&p,x,ri);
    }
    return cost;
}
static void collect(const int16_t *s,uint32_t n,ReadSigma rs,int cfg,uint32_t *counts){
    if(n<=1)return;
    uint32_t cstart=0;
    while(cstart<n){
        uint32_t cn=(n-cstart<CHUNK)?(n-cstart):CHUNK;
        Pred p=pred_init(s[cstart],rs.sq,rs.mean,rs.stdq,cfg);
        for(uint32_t i=1;i<cn;i++){
            int32_t x=s[cstart+i]; int32_t ri=x-pred_round(&p);
            int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
            uint32_t ctx=ctx_of(&p); int eb; uint32_t sym=sym_of(ri_sym,&eb);
            counts[(size_t)ctx*NSYM+sym]++;
            pred_update(&p,x,ri);
        }
        cstart+=cn;
    }
}

// Context variant definitions
#define NVAR 14
static const char *var_names[NVAR] = {
 "base1080", "vol4", "prev2_4", "signrun4", "vol4_prev2_4", "vol4_signrun4",
 "prev2_4_signrun4", "vol4_prev2_4_signrun4", "peb9", "age12", "pab6", "lvb8",
 "phase4", "vol8"
};
static int var_nctx[NVAR] = {
 NCTX, NCTX*4, NCTX*4, NCTX*4, NCTX*16, NCTX*16,
 NCTX*16, NCTX*64, NCTX*9, 12*6*5*2*2, 9*6*6*2*2, 9*8*5*2*2,
 NCTX*4, NCTX*8
};
static uint32_t *tr_cnt[NVAR], *va_cnt[NVAR];

static inline uint32_t ctx_var(int v,const Pred *p,int32_t vol,int32_t prev2,int32_t run,int prev_eb,uint32_t i){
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
        case 5: return (base*4+vb4)*4+rb;
        case 6: return (base*4+p2b)*4+rb;
        case 7: return ((base*4+vb4)*4+p2b)*4+rb;
        case 8: return base*9+peb;
        case 9: { uint32_t ag12=p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<6?4:p->age<8?5:p->age<12?6:p->age<16?7:p->age<24?8:p->age<32?9:p->age<64?10:11;
                  return ((((ag12*6+lvb)*5+pab)*2+pv)*2+s2); }
        case 10: { uint32_t p6=a<4?0:a<8?1:a<12?2:a<24?3:a<48?4:5; return ((((agb*6+lvb)*6+p6)*2+pv)*2+s2); }
        case 11: { int64_t dn2=(d*16*p->inv_std)>>20; int64_t dc2=dn2<-32?-32:dn2>31?31:dn2; uint32_t lv8=(uint32_t)((dc2+32)>>3); if(lv8>7)lv8=7; return ((((agb*8+lv8)*5+pab)*2+pv)*2+s2); }
        case 12: return base*4+(i&3);
        case 13: return base*8+vb8;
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
    // print config histogram
    int ch[NCFG]={0}; for(uint64_t r=0;r<c.n_reads;r++)ch[cfgs[r]]++;
    printf("corpus %s reads=%llu samples=%llu\n",path,(unsigned long long)c.n_reads,(unsigned long long)c.total);
    printf("cfgs:"); for(int i=0;i<NCFG;i++)if(ch[i])printf(" %d:%d",i,ch[i]); printf("\n");
    for(int v=0;v<NVAR;v++){
        tr_cnt[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t));
        va_cnt[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t));
    }
    // exact/fine symbolization counts under base context
    uint32_t *fine_tr=calloc((size_t)NCTX*512,sizeof(uint32_t));
    uint32_t *fine_va=calloc((size_t)NCTX*512,sizeof(uint32_t));
    uint32_t *ex_tr=calloc((size_t)NCTX*512,sizeof(uint32_t));
    uint32_t *ex_va=calloc((size_t)NCTX*512,sizeof(uint32_t));
    uint64_t Ntr=0,Nva=0,eb_tr=0,eb_va=0,ebf_tr=0,ebf_va=0,ebe_tr=0,ebe_va=0;
    uint64_t big_tr=0,big_va=0;
    for(uint64_t r=0;r<c.n_reads;r++){
        const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        int is_val=(r%5)>=3;
        ReadSigma rsv=rs[r]; int cfg=cfgs[r];
        uint32_t cstart=0;
        while(cstart<n){
            uint32_t cn=(n-cstart<CHUNK)?(n-cstart):CHUNK;
            Pred p=pred_init(s[cstart],rsv.sq,rsv.mean,rsv.stdq,cfg);
            int32_t vol=0,run=0,lastsign=0; int32_t rh[2]={0,0}; int prev_eb=0;
            for(uint32_t i=1;i<cn;i++){
                int32_t x=s[cstart+i]; int32_t ri=x-pred_round(&p);
                int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
                int eb; uint32_t sym=sym_of(ri_sym,&eb);
                int ebf; uint32_t symf=sym_fine(ri_sym,&ebf);
                int ebe; uint32_t syme=sym_exact(ri_sym,&ebe);
                int32_t a=ri<0?-ri:ri;
                uint32_t idx[NVAR];
                for(int v=0;v<NVAR;v++) idx[v]=ctx_var(v,&p,vol,rh[1],run,prev_eb,i);
                uint32_t **dst = is_val ? va_cnt : tr_cnt;
                for(int v=0;v<NVAR;v++) dst[v][(size_t)idx[v]*NSYM+sym]++;
                uint32_t base=idx[0];
                if(is_val){ fine_va[(size_t)base*512+symf]++; ex_va[(size_t)base*512+syme]++; eb_va+=eb; ebf_va+=ebf; ebe_va+=ebe; Nva++; if(ebe==32)big_va++; }
                else { fine_tr[(size_t)base*512+symf]++; ex_tr[(size_t)base*512+syme]++; eb_tr+=eb; ebf_tr+=ebf; ebe_tr+=ebe; Ntr++; if(ebe==32)big_tr++; }
                pred_update(&p,x,ri);
                vol=(vol*7+a)>>3;
                rh[1]=rh[0]; rh[0]=ri;
                int sg=ri<0?-1:1; if(sg==lastsign)run++; else {run=1;lastsign=sg;}
                prev_eb=eb;
            }
            cstart+=cn;
        }
    }
    printf("train=%llu val=%llu\n",(unsigned long long)Ntr,(unsigned long long)Nva);
    // base distribution from train
    double base_p[NSYM]; uint64_t bt=0;
    for(int s=0;s<NSYM;s++){uint64_t t=0;for(int cc=0;cc<NCTX;cc++)t+=tr_cnt[0][(size_t)cc*NSYM+s];base_p[s]=(double)t;bt+=t;}
    for(int s=0;s<NSYM;s++)base_p[s]=(base_p[s]+0.5)/(bt+0.5*NSYM);
    double base_val=0;
    for(int v=0;v<NVAR;v++){
        double h=0; uint64_t N=0;
        for(int cc=0;cc<var_nctx[v];cc++){
            uint64_t tot=0; for(int s=0;s<NSYM;s++)tot+=tr_cnt[v][(size_t)cc*NSYM+s]+va_cnt[v][(size_t)cc*NSYM+s];
            if(!tot)continue; double hc=0;
            for(int s=0;s<NSYM;s++){uint64_t x=tr_cnt[v][(size_t)cc*NSYM+s]+va_cnt[v][(size_t)cc*NSYM+s];if(x){double pp=(double)x/tot;hc-=pp*log2(pp);}}
            h+=hc*tot; N+=tot;
        }
        h/=N;
        double best=1e9; int besta=0;
        for(int ai=0;ai<5;ai++){int alphas[5]={0,2,8,32,128}; double bits=0; uint64_t V=0;
            for(int cc=0;cc<var_nctx[v];cc++){
                const uint32_t *tc=tr_cnt[v]+(size_t)cc*NSYM; const uint32_t *vc=va_cnt[v]+(size_t)cc*NSYM;
                uint64_t tot=0; for(int s=0;s<NSYM;s++)tot+=tc[s];
                for(int s=0;s<NSYM;s++) if(vc[s]){double pp=(tc[s]+alphas[ai]*base_p[s])/(tot+alphas[ai]); if(pp<1e-12)pp=1e-12; bits+=(double)vc[s]*(-log2(pp)); V+=vc[s];}
            }
            double ce=V?bits/V:0; if(ce<best){best=ce;besta=alphas[ai];}
        }
        if(v==0)base_val=best;
        printf("%-26s nctx=%7d H_in=%.5f valCE=%.5f (a=%d) d_val=%+.5f\n",var_names[v],var_nctx[v],h,best,besta,best-base_val);
        fflush(stdout);
    }
    // symbolization comparison under base context (val CE with train smoothing)
    double base_fine[512]; uint64_t btf=0;
    for(int s=0;s<512;s++){uint64_t t=0;for(int cc=0;cc<NCTX;cc++)t+=fine_tr[(size_t)cc*512+s];base_fine[s]=(double)t;btf+=t;}
    for(int s=0;s<512;s++)base_fine[s]=(base_fine[s]+0.5)/(btf+0.5*512);
    double base_ex[512]; uint64_t bte=0;
    for(int s=0;s<512;s++){uint64_t t=0;for(int cc=0;cc<NCTX;cc++)t+=ex_tr[(size_t)cc*512+s];base_ex[s]=(double)t;bte+=t;}
    for(int s=0;s<512;s++)base_ex[s]=(base_ex[s]+0.5)/(bte+0.5*512);
    double ce144=0,cefine=0,ceex=0; uint64_t V=0;
    for(int cc=0;cc<NCTX;cc++){
        const uint32_t *tc=tr_cnt[0]+(size_t)cc*NSYM; const uint32_t *vc=va_cnt[0]+(size_t)cc*NSYM;
        uint64_t tot=0; for(int s=0;s<NSYM;s++)tot+=tc[s];
        for(int s=0;s<NSYM;s++) if(vc[s]){double pp=(tc[s]+8*base_p[s])/(tot+8); if(pp<1e-12)pp=1e-12; ce144+=(double)vc[s]*(-log2(pp));}
        const uint32_t *tcf=fine_tr+(size_t)cc*512; const uint32_t *vcf=fine_va+(size_t)cc*512;
        uint64_t totf=0; for(int s=0;s<512;s++)totf+=tcf[s];
        for(int s=0;s<512;s++) if(vcf[s]){double pp=(tcf[s]+8*base_fine[s])/(totf+8); if(pp<1e-12)pp=1e-12; cefine+=(double)vcf[s]*(-log2(pp));}
        const uint32_t *tce=ex_tr+(size_t)cc*512; const uint32_t *vce=ex_va+(size_t)cc*512;
        uint64_t tote=0; for(int s=0;s<512;s++)tote+=tce[s];
        for(int s=0;s<512;s++) if(vce[s]){double pp=(tce[s]+8*base_ex[s])/(tote+8); if(pp<1e-12)pp=1e-12; ceex+=(double)vce[s]*(-log2(pp));}
        V+=0;
    }
    double nv=(double)Nva;
    printf("symbolization (val): sym144 CE=%.5f + eb=%.5f = %.5f\n",ce144/nv,(double)eb_va/nv,ce144/nv+(double)eb_va/nv);
    printf("symbolization (val): symfine CE=%.5f + eb=%.5f = %.5f (escape rate %.6f)\n",cefine/nv,(double)ebf_va/nv,cefine/nv+(double)ebf_va/nv,(double)big_va/nv);
    printf("symbolization (val): symexact CE=%.5f + eb=%.5f = %.5f (escape rate %.6f)\n",ceex/nv,(double)ebe_va/nv,ceex/nv+(double)ebe_va/nv,(double)big_va/nv);
    return 0;
}
