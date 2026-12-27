// SCM2 context variant analysis: train/val static-table cross-entropy with backoff.
#include "common.h"
#include "s2_consts.h"

#define NCTX 1080
#define NSYM 144
#define TOT 8192
#define NCFG 16
#define SUB 32768
#define NVAR 17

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
static inline uint32_t ctx_parts(const Pred *p,int *agb_o,int *lvb_o,int *pab_o,int *pv_o,int *s2_o){
    int64_t d=(int64_t)(p->level>>8)-p->mean; int64_t dn=(d*16*p->inv_std)>>20;
    int64_t dc=dn<-32?-32:dn>31?31:dn; uint32_t lvb=S2_LV_TAB[(dc+32)&63];
    uint32_t agb=p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<8?4:p->age<16?5:p->age<32?6:p->age<64?7:8;
    int32_t a=p->prev<0?-p->prev:p->prev; uint32_t pab=a<6?0:a<12?1:a<24?2:a<48?3:4;
    uint32_t pv=p->prev<0?1:0; uint32_t s2=p->sq<54?0:1;
    *agb_o=agb;*lvb_o=lvb;*pab_o=pab;*pv_o=pv;*s2_o=s2;
    return ((((agb*6+lvb)*5+pab)*2+pv)*2+s2);
}
static inline uint32_t sym_of(int32_t ri){
    int32_t a=ri<0?-ri:ri; uint32_t neg=ri<0?1:0;
    if(a<=3){if(a==0)return 0;return 1+(uint32_t)(a-1)*2+neg;}
    if(a<28)return 7+(uint32_t)(a-4)/2*2+neg;
    if(a<60)return 31+(uint32_t)(a-28)/4*2+neg;
    if(a<124)return 47+(uint32_t)(a-60)/8*2+neg;
    if(a<252)return 63+(uint32_t)(a-124)/16*2+neg;
    if(a<508)return 79+(uint32_t)(a-252)/32*2+neg;
    if(a<1020)return 95+(uint32_t)(a-508)/64*2+neg;
    if(a<2044)return 111+(uint32_t)(a-1020)/128*2+neg;
    if(a<4092)return 127+(uint32_t)(a-2044)/256*2+neg;
    return 143;
}
static inline uint16_t log2_fix(uint32_t f){
    if(f<=1)return 0; uint32_t b=0,v=f; while((1u<<(b+1))<=v)b++;
    uint32_t mant=b<=8?(v<<(8-b))-256:(v>>(b-8))-256;
    return (uint16_t)(b*256+S2_LOG2_MANT[mant&255]);
}
static void normalize(const uint32_t *counts,uint16_t *freq,uint32_t *cum){
    uint32_t f[NSYM]; uint64_t rem[NSYM];
    for(int c=0;c<NCTX;c++){
        const uint32_t *cnt=counts+(size_t)c*NSYM; uint64_t total=0; uint32_t nz=0;
        for(int s=0;s<NSYM;s++)if(cnt[s]){total+=cnt[s];nz++;}
        if(!total){for(int s=0;s<NSYM;s++){freq[(size_t)c*NSYM+s]=0;cum[(size_t)c*NSYM+s]=0;}continue;}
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
        uint32_t acc=0;
        for(int s=0;s<NSYM;s++){freq[(size_t)c*NSYM+s]=(uint16_t)f[s];cum[(size_t)c*NSYM+s]=acc;acc+=f[s];}
    }
}
static uint64_t eval_cfg(const int16_t *s,uint32_t n,ReadSigma rs,int cfg,const uint16_t *freq,const uint16_t *log2t){
    Pred p=pred_init(s[0],rs.sq,rs.mean,rs.stdq,cfg); uint64_t cost=0;
    for(uint32_t i=1;i<n;i++){
        int32_t x=s[i]; int32_t ri=x-pred_round(&p);
        int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
        int a1,l1,p1,v1,s1; uint32_t ctx=ctx_parts(&p,&a1,&l1,&p1,&v1,&s1);
        uint32_t sym=sym_of(ri_sym);
        uint16_t fv=freq[(size_t)ctx*NSYM+sym];
        if(!fv)cost+=20*256; else cost+=(13*256-log2t[fv]);
        int32_t a=ri<0?-ri:ri; int eb=a<=3?0:a<28?1:a<60?2:a<124?3:a<252?4:a<508?5:a<1020?6:a<2044?7:a<4092?8:32;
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
        int a1,l1,p1,v1,s1; uint32_t ctx=ctx_parts(&p,&a1,&l1,&p1,&v1,&s1);
        uint32_t sym=sym_of(ri_sym);
        counts[(size_t)ctx*NSYM+sym]++;
        pred_update(&p,x,ri);
    }
}

static const char *var_names[NVAR] = {
 "base","sq4_ref","sq8_ref","sq16_ref","sq8_vol4","sq8_vol4_prev2","sq8_vol4_signrun",
 "sq8_vol4_prev2_signrun","sq8_vol4_prev2_peb","vol4_prev2_signrun","sq8_prev2_signrun",
 "sq8_vol8","sq8_vol4_peb","sq8_vol4_prev2_peb_signrun","sq16_vol4_prev2",
 "sq8_vol4_phase4","sq8_vol4_prev2_phase4"};
static int var_nctx[NVAR] = {
 NCTX, NCTX*4, NCTX*8, NCTX*16, NCTX*8*4, NCTX*8*4*4, NCTX*8*4*4,
 NCTX*8*4*4*4, NCTX*8*4*4*9, NCTX*4*4*4, NCTX*8*4*4,
 NCTX*8*8, NCTX*8*4*9, NCTX*8*4*4*9*4, NCTX*16*4*4,
 NCTX*8*4*4, NCTX*8*4*4*4};
static uint32_t *tr_cnt[NVAR], *va_cnt[NVAR];

static double eval_val(const uint32_t *tr,const uint32_t *va,int nctx,const double *base_p,int alpha){
    double bits=0; uint64_t N=0;
    for(int c=0;c<nctx;c++){
        const uint32_t *tc=tr+(size_t)c*NSYM; const uint32_t *vc=va+(size_t)c*NSYM;
        uint64_t tot=0; for(int s=0;s<NSYM;s++)tot+=tc[s];
        for(int s=0;s<NSYM;s++) if(vc[s]){
            double p=(tc[s]+alpha*base_p[s])/(tot+alpha);
            if(p<1e-12)p=1e-12;
            bits+=(double)vc[s]*(-log2(p)); N+=vc[s];
        }
    }
    return N?bits/N:0;
}

int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c=load_corpus(path);
    uint32_t *counts=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    uint16_t *freq=calloc((size_t)NCTX*NSYM,sizeof(uint16_t));
    uint32_t *cum=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    uint16_t *log2t=calloc(TOT+1,sizeof(uint16_t));
    for(int f=2;f<=TOT;f++)log2t[f]=log2_fix(f);
    ReadSigma *rs=malloc(sizeof(ReadSigma)*c.n_reads);
    uint8_t *cfgs=calloc(c.n_reads,1);
    for(uint64_t r=0;r<c.n_reads;r++)rs[r]=read_sigma(c.sigs[r],c.lens[r]);
    for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],0,counts);
    normalize(counts,freq,cum);
    for(int it=0;it<2;it++){
        for(uint64_t r=0;r<c.n_reads;r++){
            uint32_t n=c.lens[r]; if(n<=1)continue;
            uint32_t nn=n>SUB?SUB:n; uint64_t best=~0ULL; int bc=0;
            for(int ci=0;ci<NCFG;ci++){uint64_t cost=eval_cfg(c.sigs[r],nn,rs[r],ci,freq,log2t);if(cost<best){best=cost;bc=ci;}}
            cfgs[r]=(uint8_t)bc;
        }
        memset(counts,0,(size_t)NCTX*NSYM*sizeof(uint32_t));
        for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],counts);
        normalize(counts,freq,cum);
    }
    for(int v=0;v<NVAR;v++){
        tr_cnt[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t));
        va_cnt[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t));
    }
    uint64_t Ntr=0,Nva=0;
    for(uint64_t r=0;r<c.n_reads;r++){
        const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        int is_val=(r%5)>=3;
        ReadSigma rsv=rs[r]; int cfg=cfgs[r];
        Pred p=pred_init(s[0],rsv.sq,rsv.mean,rsv.stdq,cfg);
        int32_t vol=0, run=0, lastsign=0; int32_t rh[4]={0,0,0,0}; int prev_eb=0, prev_sym=0;
        for(uint32_t i=1;i<n;i++){
            int32_t x=s[i]; int32_t ri=x-pred_round(&p);
            int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
            int agb,lvb,pab,pv,s2; uint32_t ctx=ctx_parts(&p,&agb,&lvb,&pab,&pv,&s2);
            uint32_t sym=sym_of(ri_sym);
            int32_t a=ri<0?-ri:ri;
            int eb=a<=3?0:a<28?1:a<60?2:a<124?3:a<252?4:a<508?5:a<1020?6:a<2044?7:a<4092?8:32;
            int sq8=p.sq>>5; if(sq8>7)sq8=7;
            int sq16=p.sq>>4; if(sq16>15)sq16=15;
            int sq32=p.sq>>3; if(sq32>31)sq32=31;
            int64_t d=(int64_t)(p.level>>8)-p.mean; int64_t dn=(d*16*p.inv_std)>>20; int64_t dc=dn<-32?-32:dn>31?31:dn;
            int lvbsign=d>=0?1:0;
            int phase4=i&3, phase8=i&7;
            int vb4 = vol < (rsv.sq>>1) ? 0 : vol < rsv.sq ? 1 : vol < (rsv.sq*2) ? 2 : 3;
            int vb8 = vol*8/(rsv.sq+1); if(vb8>7)vb8=7;
            int rb = run<2?0:run<4?1:run<8?2:3; // prior run (causal)
            int32_t a2=rh[1]<0?-rh[1]:rh[1]; int p2b=a2<6?0:a2<12?1:a2<24?2:3;
            int peb=prev_eb>8?8:prev_eb;
            int ctx_sq4=((((agb*6+lvb)*5+pab)*2+pv)*2+s2)*4+(p.sq>>6);
            int ctx_sq8=((((agb*6+lvb)*5+pab)*2+pv)*2+s2)*8+sq8;
            int ctx_sq16=((((agb*6+lvb)*5+pab)*2+pv)*2+s2)*16+sq16;
            uint32_t idx[NVAR];
            idx[0]=ctx;
            idx[1]=ctx_sq4;
            idx[2]=ctx_sq8;
            idx[3]=ctx_sq16;
            idx[4]=ctx_sq8*4+vb4;
            idx[5]=(ctx_sq8*4+vb4)*4+p2b;
            idx[6]=(ctx_sq8*4+vb4)*4+rb;
            idx[7]=((ctx_sq8*4+vb4)*4+p2b)*4+rb;
            idx[8]=((ctx_sq8*4+vb4)*4+p2b)*9+peb;
            idx[9]=((ctx*4+vb4)*4+p2b)*4+rb;
            idx[10]=((ctx_sq8*4+p2b)*4+rb);
            idx[11]=ctx_sq8*8+vb8;
            idx[12]=(ctx_sq8*4+vb4)*9+peb;
            idx[13]=(((ctx_sq8*4+vb4)*4+p2b)*9+peb)*4+rb;
            idx[14]=(ctx_sq16*4+vb4)*4+p2b;
            idx[15]=(ctx_sq8*4+vb4)*4+phase4;
            idx[16]=((ctx_sq8*4+vb4)*4+p2b)*4+phase4;
            uint32_t **dst = is_val ? va_cnt : tr_cnt;
            for(int v=0;v<NVAR;v++) dst[v][(size_t)idx[v]*NSYM+sym]++;
            if(is_val)Nva++; else Ntr++;
            pred_update(&p,x,ri);
            vol=(vol*7+a)>>3;
            rh[3]=rh[2];rh[2]=rh[1];rh[1]=rh[0];rh[0]=ri;
            int sg=ri<0?-1:1; if(sg==lastsign)run++; else {run=1;lastsign=sg;}
            prev_eb=eb; prev_sym=sym;
        }
    }
    // base distribution from train
    double base_p[NSYM]; uint64_t bt=0;
    for(int s=0;s<NSYM;s++){uint64_t t=0;for(int cc=0;cc<NCTX;cc++)t+=tr_cnt[0][(size_t)cc*NSYM+s];base_p[s]=(double)t;bt+=t;}
    for(int s=0;s<NSYM;s++)base_p[s]=(base_p[s]+0.5)/(bt+0.5*NSYM);
    printf("corpus %s train %llu val %llu\n",path,(unsigned long long)Ntr,(unsigned long long)Nva);
    double base_val=0;
    for(int v=0;v<NVAR;v++){
        // in-sample H on train+val
        double h=0; uint64_t N=0;
        for(int cc=0;cc<var_nctx[v];cc++){
            uint64_t tot=0; for(int s=0;s<NSYM;s++)tot+=tr_cnt[v][(size_t)cc*NSYM+s]+va_cnt[v][(size_t)cc*NSYM+s];
            if(!tot)continue; double hc=0;
            for(int s=0;s<NSYM;s++){uint64_t x=tr_cnt[v][(size_t)cc*NSYM+s]+va_cnt[v][(size_t)cc*NSYM+s];if(x){double pp=(double)x/tot;hc-=pp*log2(pp);}}
            h+=hc*tot; N+=tot;
        }
        h/=N;
        double best=1e9; int besta=0;
        for(int ai=0;ai<5;ai++){int alphas[5]={0,2,8,32,128};double ce=eval_val(tr_cnt[v],va_cnt[v],var_nctx[v],base_p,alphas[ai]);if(ce<best){best=ce;besta=alphas[ai];}}
        if(v==0)base_val=best;
        printf("%-22s nctx=%6d  H_in=%.5f  valCE=%.5f (alpha=%d)  delta_vs_base=%.5f\n",var_names[v],var_nctx[v],h,best,besta,best-base_val);
    }
    return 0;
}
