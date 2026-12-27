// Parametric per-context residual models vs empirical SCM2 table (signal_subset).
#include "common.h"
#include "s2_consts.h"
#define NCTX 1080
#define NSYM 144
#define TOT 8192
#define NCFG 16
#define SUB 32768
#define RMAX 4095
#define NR (2*RMAX+1)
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
    int32_t level=lvl_u+(int32_t)(((int64_t)w*(((int64_t)x<<8)-lvl_u))>>8);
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
static inline uint16_t log2_fix(uint32_t f){
    if(f<=1)return 0; uint32_t b=0,v=f; while((1u<<(b+1))<=v)b++;
    uint32_t mant=b<=8?(v<<(8-b))-256:(v>>(b-8))-256;
    return (uint16_t)(b*256+S2_LOG2_MANT[mant&255]);
}
static void normalize(const uint32_t *counts,uint16_t *freq){
    uint32_t f[NSYM]; uint64_t rem[NSYM];
    for(int c=0;c<NCTX;c++){
        const uint32_t *cnt=counts+(size_t)c*NSYM; uint64_t total=0; uint32_t nz=0;
        for(int s=0;s<NSYM;s++)if(cnt[s]){total+=cnt[s];nz++;}
        if(!total){for(int s=0;s<NSYM;s++)freq[(size_t)c*NSYM+s]=0;continue;}
        uint64_t R=TOT-nz,sum=0;
        for(int s=0;s<NSYM;s++){
            if(cnt[s]){uint64_t prod=(uint64_t)cnt[s]*R;uint64_t fl=prod/total;rem[s]=prod-fl*total;f[s]=(uint32_t)(1+fl);sum+=f[s];}
            else{f[s]=0;rem[s]=0;}
        }
        uint64_t left=TOT-sum;
        for(uint64_t k=0;k<left;k++){
            int best=-1;uint64_t bv=0;
            for(int s=0;s<NSYM;s++)if(cnt[s]&&rem[s]>bv){bv=rem[s];best=s;}
            if(best<0)break; f[best]++; rem[best]=0;
        }
        for(int s=0;s<NSYM;s++)freq[(size_t)c*NSYM+s]=(uint16_t)f[s];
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
    Pred p=pred_init(s[0],rs.sq,rs.mean,rs.stdq,cfg);
    for(uint32_t i=1;i<n;i++){
        int32_t x=s[i]; int32_t ri=x-pred_round(&p);
        int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
        uint32_t ctx=ctx_of(&p); int eb; uint32_t sym=sym_of(ri_sym,&eb);
        counts[(size_t)ctx*NSYM+sym]++;
        pred_update(&p,x,ri);
    }
}
int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c=load_corpus(path);
    uint32_t *counts=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    uint16_t *freq=calloc((size_t)NCTX*NSYM,sizeof(uint16_t));
    uint16_t *log2t=calloc(TOT+1,sizeof(uint16_t));
    for(int f=2;f<=TOT;f++)log2t[f]=log2_fix(f);
    ReadSigma *rs=malloc(sizeof(ReadSigma)*c.n_reads);
    uint8_t *cfgs=calloc(c.n_reads,1);
    for(uint64_t r=0;r<c.n_reads;r++)rs[r]=read_sigma(c.sigs[r],c.lens[r]);
    for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],0,counts);
    normalize(counts,freq);
    for(int it=0;it<2;it++){
        for(uint64_t r=0;r<c.n_reads;r++){
            uint32_t n=c.lens[r]; if(n<=1)continue;
            uint32_t nn=n>SUB?SUB:n; uint64_t best=~0ULL; int bc=0;
            for(int ci=0;ci<NCFG;ci++){uint64_t cost=eval_cfg(c.sigs[r],nn,rs[r],ci,freq,log2t);if(cost<best){best=cost;bc=ci;}}
            cfgs[r]=(uint8_t)bc;
        }
        memset(counts,0,(size_t)NCTX*NSYM*sizeof(uint32_t));
        for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],counts);
        normalize(counts,freq);
    }
    // residual histograms per ctx (ri_sym clipped to +-RMAX; count escapes separately)
    uint32_t *hist=calloc((size_t)NCTX*NR,sizeof(uint32_t));
    uint64_t *ctx_tot=calloc(NCTX,sizeof(uint64_t));
    uint64_t esc=0, N=0;
    for(uint64_t r=0;r<c.n_reads;r++){
        const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        ReadSigma rv=rs[r]; Pred p=pred_init(s[0],rv.sq,rv.mean,rv.stdq,cfgs[r]);
        for(uint32_t i=1;i<n;i++){
            int32_t x=s[i]; int32_t ri=x-pred_round(&p);
            int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
            uint32_t ctx=ctx_of(&p);
            if(ri_sym>=-RMAX && ri_sym<=RMAX){hist[(size_t)ctx*NR+ri_sym+RMAX]++; ctx_tot[ctx]++;}
            else esc++;
            N++;
            pred_update(&p,x,ri);
        }
    }
    // empirical H(r|ctx) on clipped residuals
    double h_emp=0;
    for(int cc=0;cc<NCTX;cc++){
        uint64_t tot=ctx_tot[cc]; if(!tot)continue; double h=0;
        const uint32_t *hh=hist+(size_t)cc*NR;
        for(int v=0;v<NR;v++)if(hh[v]){double pp=(double)hh[v]/tot;h-=pp*log2(pp);}
        h_emp+=h*tot;
    }
    h_emp/=N;
    printf("N=%llu esc=%llu H_emp(r|ctx)=%.5f b/s\n",(unsigned long long)N,(unsigned long long)esc,h_emp);
    // Fit per-context parametric models: Laplace(mu,b), Gaussian(mu,sigma), GenGauss(beta,mu,b)
    // Precompute log2 P for grid of b values (continuous approx with normalization over integers)
    // For speed: for each ctx, collect nonzero (r,count) list.
    double *nll_lap=calloc(NCTX,sizeof(double));
    double *nll_gau=calloc(NCTX,sizeof(double));
    double *nll_gg=calloc(NCTX,sizeof(double));
    double *nll_mix=calloc(NCTX,sizeof(double));
    double *best_b_lap=calloc(NCTX,sizeof(double));
    int *best_mu_lap=calloc(NCTX,sizeof(int));
    // grid
    double bs[64]; int nbs=0;
    for(int i=0;i<64;i++){ double b=0.5*pow(1.12,i); if(b>1024)break; bs[nbs++]=b; }
    double betas[4]={0.75,1.0,1.5,2.0};
    for(int cc=0;cc<NCTX;cc++){
        const uint32_t *hh=hist+(size_t)cc*NR; uint64_t tot=ctx_tot[cc]; if(!tot)continue;
        // collect nonzero
        static int rv[NR]; static uint32_t rc[NR]; int nz=0;
        for(int v=0;v<NR;v++)if(hh[v]){rv[nz]=v-RMAX; rc[nz]=hh[v]; nz++;}
        // Laplace grid: mu in [-12,12] step 2, b grid
        double best=1e30; int bmu=0; double bb=1;
        for(int mu=-12;mu<=12;mu+=2){
            for(int bi=0;bi<nbs;bi++){
                double b=bs[bi]; double logz=0; // log2 sum exp(-|r-mu|/b) over r in [-RMAX,RMAX] ~ 2b/(1-exp(-1/b)) approx
                // exact-ish normalization: sum_{r=-RMAX..RMAX} exp(-|r-mu|/b) = 1 + sum_{d=1..} exp(-d/b) for both sides
                double s1=0; for(int d=1;d<=RMAX+12;d++){double e=exp(-d/b); s1+=e; if(e<1e-12)break;}
                double z=1.0+2.0*s1; // approx (mu small)
                double log2z=log2(z);
                double nll=0;
                for(int k=0;k<nz;k++){double lp=-fabs((double)(rv[k]-mu))/b/log(2.0)-log2z; nll-=rc[k]*lp;}
                if(nll<best){best=nll;bmu=mu;bb=b;}
            }
        }
        nll_lap[cc]=best; best_b_lap[cc]=bb; best_mu_lap[cc]=bmu;
        // Gaussian
        best=1e30;
        for(int mu=-12;mu<=12;mu+=2){
            for(int bi=0;bi<nbs;bi++){
                double sd=bs[bi]*1.4; double z=0; for(int d=-RMAX;d<=RMAX;d+=1){double e=exp(-0.5*(d-mu)*(d-mu)/(sd*sd)); z+=e; if(d>mu+8*sd)break;}
                // symmetric approx: compute z via sum over d=0..RMAX
                double zz=0; for(int d=0;d<=RMAX;d++){double e=exp(-0.5*(d-mu)*(d-mu)/(sd*sd)); zz+=e; if(d>mu+10*sd)break;}
                zz=2*zz-exp(-0.5*mu*mu/(sd*sd));
                double log2z=log2(zz);
                double nll=0;
                for(int k=0;k<nz;k++){double lp=-0.5*(rv[k]-mu)*(rv[k]-mu)/(sd*sd)/log(2.0)-log2z; nll-=rc[k]*lp;}
                if(nll<best)best=nll;
            }
        }
        nll_gau[cc]=best;
        // Generalized Gaussian: beta in {0.75,1,1.5,2}, mu in {-6,-3,0,3,6}, b grid
        best=1e30;
        for(int bi_beta=0;bi_beta<4;bi_beta++){
            double beta=betas[bi_beta];
            for(int mu=-6;mu<=6;mu+=3){
                for(int bi=0;bi<nbs;bi++){
                    double a=bs[bi]; // scale
                    // z = sum exp(-(|r-mu|/a)^beta) over r
                    double z=0; for(int d=0;d<=RMAX;d++){double e=exp(-pow(d/a,beta)); z+=e; if(e<1e-12)break;}
                    double zz=2*z-1.0;
                    double log2z=log2(zz);
                    double nll=0;
                    for(int k=0;k<nz;k++){double lp=-pow(fabs((double)(rv[k]-mu))/a,beta)/log(2.0)-log2z; nll-=rc[k]*lp;}
                    if(nll<best)best=nll;
                }
            }
        }
        nll_gg[cc]=best;
        // Two-sided Laplace (asymmetric): mu in {-6,-3,0,3,6}, b_left, b_right from grid (coarse: ratio 0.5,1,2)
        best=1e30;
        for(int mu=-6;mu<=6;mu+=3){
            for(int bi=0;bi<nbs;bi+=2){
                for(int ri2=0;ri2<3;ri2++){
                    double bl=bs[bi], br=bs[bi]*(ri2==0?0.5:ri2==1?1.0:2.0);
                    double sl=0,sr=0;
                    for(int d=1;d<=RMAX;d++){double e=exp(-d/bl); sl+=e; if(e<1e-12)break;}
                    for(int d=1;d<=RMAX;d++){double e=exp(-d/br); sr+=e; if(e<1e-12)break;}
                    double zz=1.0+sl+sr; double log2z=log2(zz);
                    double nll=0;
                    for(int k=0;k<nz;k++){
                        double d=(double)(rv[k]-mu); double b=d>=0?br:bl;
                        double lp=-fabs(d)/b/log(2.0)-log2z; nll-=rc[k]*lp;
                    }
                    if(nll<best)best=nll;
                }
            }
        }
        nll_mix[cc]=best;
    }
    double tl=0,tg=0,tgg=0,tmix=0;
    for(int cc=0;cc<NCTX;cc++){tl+=nll_lap[cc];tg+=nll_gau[cc];tgg+=nll_gg[cc];tmix+=nll_mix[cc];}
    printf("Laplace(mu,b)  CE=%.5f b/s (delta %+.5f)\n",tl/N,tl/N-h_emp);
    printf("Gaussian(mu,s) CE=%.5f b/s (delta %+.5f)\n",tg/N,tg/N-h_emp);
    printf("GenGauss       CE=%.5f b/s (delta %+.5f)\n",tgg/N,tgg/N-h_emp);
    printf("TwoSideLaplace CE=%.5f b/s (delta %+.5f)\n",tmix/N,tmix/N-h_emp);
    return 0;
}
