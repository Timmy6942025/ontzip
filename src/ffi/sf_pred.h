#ifndef FRONTIER_PRED_H
#define FRONTIER_PRED_H
#include "sf_common.h"
#include "sf_s2_consts.h"
#include <pthread.h>
#define NCTX 1080
#define NSYM 144
#define NCFG 16
#define SUB 32768
#define CHUNK 1048576

static float g_log2_age[65536];
static float g_log2_since[1001];
static uint16_t g_sym_tab[4092];
static int32_t g_gains_lo[64];
static uint8_t g_ag_tab[64];
static uint8_t g_pab_tab[48];
static pthread_once_t g_tables_once = PTHREAD_ONCE_INIT;

static inline uint32_t sym_base_pos(int32_t a) {
    if (a <= 3) { if (a == 0) return 0; return 1 + (uint32_t)(a - 1) * 2; }
    if (a < 28) return 7 + (uint32_t)(a - 4) / 2 * 2;
    if (a < 60) return 31 + (uint32_t)(a - 28) / 4 * 2;
    if (a < 124) return 47 + (uint32_t)(a - 60) / 8 * 2;
    if (a < 252) return 63 + (uint32_t)(a - 124) / 16 * 2;
    if (a < 508) return 79 + (uint32_t)(a - 252) / 32 * 2;
    if (a < 1020) return 95 + (uint32_t)(a - 508) / 64 * 2;
    if (a < 2044) return 111 + (uint32_t)(a - 1020) / 128 * 2;
    if (a < 4092) return 127 + (uint32_t)(a - 2044) / 256 * 2;
    return 143;
}
static void sf_tables_init_fn(void) {
    for (int a = 0; a < 65536; a++) g_log2_age[a] = (float)(log2((double)a + 1.0) / 6.0);
    for (int s = 0; s <= 1000; s++) g_log2_since[s] = (float)(log2((double)s + 1.0) / 6.0);
    for (int a = 0; a < 64; a++) g_gains_lo[a] = (int32_t)(S2_GAINS[a] & 4294967295ULL);
    for (int a = 0; a < 64; a++) g_ag_tab[a] = (uint8_t)(a < 1 ? 0 : a < 2 ? 1 : a < 3 ? 2 : a < 4 ? 3 : a < 8 ? 4 : a < 16 ? 5 : a < 32 ? 6 : 7);
    for (int a = 0; a < 48; a++) g_pab_tab[a] = (uint8_t)(a < 6 ? 0 : a < 12 ? 1 : a < 24 ? 2 : 3);
    for (int a = 0; a < 4092; a++) g_sym_tab[a] = (uint16_t)sym_base_pos(a);
}
static inline void sf_tables_init(void) { pthread_once(&g_tables_once, sf_tables_init_fn); }

static uint64_t isqrt64(uint64_t v) { if (!v) return 0; uint64_t x=v,y=(x+1)/2; while(y<x){x=y;y=(x+v/x)/2;} return x; }
typedef struct { uint8_t sq; int32_t mean; uint16_t stdq; } ReadSigma;
static ReadSigma read_sigma(const int16_t *s, uint32_t n) {
    if (n == 0) { ReadSigma z = {1, 0, 1}; return z; }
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
    uint32_t ag=age<63?age:63;
    int32_t k0a=g_gains_lo[ag];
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
typedef struct { uint32_t ctx, lvb, agb, pab, pv, s2; } CtxInfo;
static inline CtxInfo ctx_info(const Pred *p){
    int64_t d=(int64_t)(p->level>>8)-p->mean; int64_t dn=(d*16*p->inv_std)>>20;
    int64_t dc=dn<-32?-32:dn>31?31:dn; uint32_t lvb=S2_LV_TAB[(dc+32)&63];
    uint32_t agb=p->age<64?g_ag_tab[p->age]:8;
    int32_t a=p->prev<0?-p->prev:p->prev; uint32_t pab=a<48?g_pab_tab[a]:4;
    uint32_t pv=p->prev<0?1:0; uint32_t s2=p->sq<54?0:1;
    CtxInfo ci; ci.lvb=lvb; ci.agb=agb; ci.pab=pab; ci.pv=pv; ci.s2=s2;
    ci.ctx=((((agb*6+lvb)*5+pab)*2+pv)*2+s2);
    return ci;
}
static inline uint32_t ctx_of(const Pred *p){ return ctx_info(p).ctx; }
static inline uint32_t sym_of(int32_t ri,int *eb_o){
    uint32_t neg=ri<0?1:0;
    int32_t a=ri<0?-ri:ri;
    uint32_t sym=a<4092?(uint32_t)g_sym_tab[a]+neg:143u;
    *eb_o=S2_EB[sym];
    return sym;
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
#endif
