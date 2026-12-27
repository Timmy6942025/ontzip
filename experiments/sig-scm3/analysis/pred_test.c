// Predictor variants: SCM2 baseline vs expanded per-read config search vs Kalman.
#include "common.h"
#include "s2_consts.h"

#define NCTX 1080
#define NSYM 144
#define TOT 8192
#define SUB 32768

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
typedef struct { int tm, rm, beta, rst, k0m, ar1; } PCfg;
typedef struct { int32_t level, prev; uint32_t age; int32_t prev_ri, T, ramp, inv_ramp, km, inv_std, sq, mean, k0m, ar1, rst; } Pred;
static Pred pred_init_c(int32_t first,int32_t sq,int32_t mean,int32_t stdq,PCfg c){
    int32_t t0=(sq*99+80)/160; int32_t T=(t0*c.tm+128)>>8;
    int32_t r0=(sq*3+5)/10; int32_t r1=(r0*c.rm+128)>>8; int32_t ramp=r1<1?1:r1; int32_t inv_ramp=32768/ramp;
    int32_t km0=256+c.beta*(sq-48); int32_t km=km0<128?128:km0>512?512:km0;
    Pred p={first<<8,0,0,0,T,ramp,inv_ramp,km,1048576/stdq,sq,mean,c.k0m,c.ar1,c.rst};
    return p;
}
static PCfg cfg_of(int i){PCfg c={S2_CFG_TM[i],S2_CFG_RM[i],S2_CFG_BETA[i],S2_CFG_RST[i],S2_CFG_K0M[i],S2_CFG_AR1[i]};return c;}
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
static uint64_t eval_cfg(const int16_t *s,uint32_t n,ReadSigma rs,PCfg c,const uint16_t *freq,const uint16_t *log2t){
    Pred p=pred_init_c(s[0],rs.sq,rs.mean,rs.stdq,c); uint64_t cost=0;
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
static void collect(const int16_t *s,uint32_t n,ReadSigma rs,PCfg c,uint32_t *counts,uint64_t *ebsum){
    if(n<=1)return;
    Pred p=pred_init_c(s[0],rs.sq,rs.mean,rs.stdq,c);
    for(uint32_t i=1;i<n;i++){
        int32_t x=s[i]; int32_t ri=x-pred_round(&p);
        int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
        uint32_t ctx=ctx_of(&p); int eb; uint32_t sym=sym_of(ri_sym,&eb);
        counts[(size_t)ctx*NSYM+sym]++; *ebsum+=eb;
        pred_update(&p,x,ri);
    }
}
static double entropy_counts(const uint32_t *counts,uint64_t *Nout){
    double h=0; uint64_t N=0;
    for(int c=0;c<NCTX;c++){
        const uint32_t *cnt=counts+(size_t)c*NSYM; uint64_t tot=0;
        for(int s=0;s<NSYM;s++)tot+=cnt[s];
        if(!tot)continue; double hc=0;
        for(int s=0;s<NSYM;s++)if(cnt[s]){double pp=(double)cnt[s]/tot;hc-=pp*log2(pp);}
        h+=hc*tot; N+=tot;
    }
    *Nout=N; return N?h/N:0;
}

// Kalman predictor state
typedef struct { int32_t L; int32_t P; int32_t prev; uint32_t age; int32_t prev_ri; } KState;
static inline int32_t k_round(int32_t L){int32_t q=L>>8,f=L&255;return q+(f>128?1:0);}

int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    int mode=argc>2?atoi(argv[2]):0; // 0 baseline, 1 coord-descent prefix, 2 coord-descent full
    Corpus c=load_corpus(path);
    uint32_t *counts=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    uint16_t *freq=calloc((size_t)NCTX*NSYM,sizeof(uint16_t));
    uint16_t *log2t=calloc(TOT+1,sizeof(uint16_t));
    for(int f=2;f<=TOT;f++)log2t[f]=log2_fix(f);
    ReadSigma *rs=malloc(sizeof(ReadSigma)*c.n_reads);
    PCfg *cfgs=malloc(sizeof(PCfg)*c.n_reads);
    for(uint64_t r=0;r<c.n_reads;r++){rs[r]=read_sigma(c.sigs[r],c.lens[r]);cfgs[r]=cfg_of(0);}
    uint64_t ebsum=0;
    for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],counts,&ebsum);
    normalize(counts,freq);
    for(int it=0;it<2;it++){
        for(uint64_t r=0;r<c.n_reads;r++){
            uint32_t n=c.lens[r]; if(n<=1)continue;
            uint32_t nn=n>SUB?SUB:n; uint64_t best=~0ULL; int bc=0;
            for(int ci=0;ci<16;ci++){uint64_t cost=eval_cfg(c.sigs[r],nn,rs[r],cfg_of(ci),freq,log2t);if(cost<best){best=cost;bc=ci;}}
            cfgs[r]=cfg_of(bc);
        }
        memset(counts,0,(size_t)NCTX*NSYM*sizeof(uint32_t)); ebsum=0;
        for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],counts,&ebsum);
        normalize(counts,freq);
    }
    uint64_t N; double h=entropy_counts(counts,&N);
    printf("mode %d baseline: H=%.5f eb=%.5f total=%.5f (N=%llu)\n",mode,h,(double)ebsum/N,h+(double)ebsum/N,(unsigned long long)N);
    if(mode==0)return 0;
    // coordinate descent per read on prefix (mode 1) or full read (mode 2)
    int tm_vals[7]={256,288,320,352,384,416,448};
    int rm_vals[5]={192,224,256,288,320};
    int beta_vals[5]={-2,0,2,4,6};
    int rst_vals[5]={16,24,32,48,64};
    int k0m_vals[5]={168,200,232,264,296};
    int ar1_vals[5]={0,16,32,48,64};
    for(int pass=0;pass<2;pass++){
        for(uint64_t r=0;r<c.n_reads;r++){
            uint32_t n=c.lens[r]; if(n<=1)continue;
            uint32_t nn=(mode==1)?(n>SUB?SUB:n):n;
            PCfg best=cfgs[r]; uint64_t bestc=eval_cfg(c.sigs[r],nn,rs[r],best,freq,log2t);
            for(int k=0;k<6;k++){
                int *vals; int nv;
                if(k==0){vals=tm_vals;nv=7;} else if(k==1){vals=rm_vals;nv=5;} else if(k==2){vals=beta_vals;nv=5;}
                else if(k==3){vals=rst_vals;nv=5;} else if(k==4){vals=k0m_vals;nv=5;} else {vals=ar1_vals;nv=5;}
                for(int vi=0;vi<nv;vi++){
                    PCfg cand=best;
                    if(k==0)cand.tm=vals[vi]; else if(k==1)cand.rm=vals[vi]; else if(k==2)cand.beta=vals[vi];
                    else if(k==3)cand.rst=vals[vi]; else if(k==4)cand.k0m=vals[vi]; else cand.ar1=vals[vi];
                    uint64_t cost=eval_cfg(c.sigs[r],nn,rs[r],cand,freq,log2t);
                    if(cost<bestc){bestc=cost;best=cand;}
                }
            }
            cfgs[r]=best;
        }
        memset(counts,0,(size_t)NCTX*NSYM*sizeof(uint32_t)); ebsum=0;
        for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],counts,&ebsum);
        normalize(counts,freq);
        h=entropy_counts(counts,&N);
        printf("mode %d pass %d: H=%.5f eb=%.5f total=%.5f\n",mode,pass,h,(double)ebsum/N,h+(double)ebsum/N);
    }
    return 0;
}
