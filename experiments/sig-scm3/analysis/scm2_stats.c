// SCM2 exact predictor/context replication + entropy breakdown and context variants.
#include "common.h"
#include "s2_consts.h"

#define NCTX 1080
#define NSYM 144
#define TOT 8192
#define TBITS 13
#define NCFG 16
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
static inline uint32_t sym_of(int32_t ri,int *eb_out,uint32_t *ev_out){
    int32_t a=ri<0?-ri:ri; uint32_t neg=ri<0?1:0;
    if(a<=3){*eb_out=0;*ev_out=0;if(a==0)return 0;return 1+(uint32_t)(a-1)*2+neg;}
    if(a<28){uint32_t d=(uint32_t)(a-4);*eb_out=1;*ev_out=d&1;return 7+(d>>1)*2+neg;}
    if(a<60){uint32_t d=(uint32_t)(a-28);*eb_out=2;*ev_out=d&3;return 31+(d>>2)*2+neg;}
    if(a<124){uint32_t d=(uint32_t)(a-60);*eb_out=3;*ev_out=d&7;return 47+(d>>3)*2+neg;}
    if(a<252){uint32_t d=(uint32_t)(a-124);*eb_out=4;*ev_out=d&15;return 63+(d>>4)*2+neg;}
    if(a<508){uint32_t d=(uint32_t)(a-252);*eb_out=5;*ev_out=d&31;return 79+(d>>5)*2+neg;}
    if(a<1020){uint32_t d=(uint32_t)(a-508);*eb_out=6;*ev_out=d&63;return 95+(d>>6)*2+neg;}
    if(a<2044){uint32_t d=(uint32_t)(a-1020);*eb_out=7;*ev_out=d&127;return 111+(d>>7)*2+neg;}
    if(a<4092){uint32_t d=(uint32_t)(a-2044);*eb_out=8;*ev_out=d&255;return 127+(d>>8)*2+neg;}
    *eb_out=32;*ev_out=(uint32_t)ri&0xFFFF;return 143;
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
        uint32_t ctx=ctx_of(&p); int eb; uint32_t ev; uint32_t sym=sym_of(ri_sym,&eb,&ev);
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
        uint32_t ctx=ctx_of(&p); int eb; uint32_t ev; uint32_t sym=sym_of(ri_sym,&eb,&ev);
        counts[(size_t)ctx*NSYM+sym]++;
        pred_update(&p,x,ri);
    }
}

// variant context accumulators
#define NVAR 8
static const char *var_names[NVAR] = {"vol4","vol8","signrun4","prev2_4","prev_eb9","age15","lvb12","combo_vol_sign"};
static int var_nctx[NVAR] = {NCTX*4, NCTX*8, NCTX*4, NCTX*4, NCTX*9, NCTX*15, NCTX*12, NCTX*4*4};
static uint32_t *var_counts[NVAR];

static double cond_entropy(const uint32_t *counts,int nctx,int nsym,uint64_t *out_n){
    double h=0; uint64_t N=0;
    for(int c=0;c<nctx;c++){
        const uint32_t *cnt=counts+(size_t)c*nsym; uint64_t tot=0;
        for(int s=0;s<nsym;s++)tot+=cnt[s];
        if(!tot)continue;
        double hc=0;
        for(int s=0;s<nsym;s++)if(cnt[s]){double p=(double)cnt[s]/tot;hc-=p*log2(p);}
        h+=hc*tot; N+=tot;
    }
    if(out_n)*out_n=N;
    return N?h/N:0;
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
    // pass 1 default cfg 0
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
    // final pass: stats + variants
    // ev histogram: offsets per sym
    int ev_off[NSYM+1]; ev_off[0]=0;
    for(int s=0;s<NSYM;s++){int eb=S2_EB[s];int w=(eb<=8)?(1<<eb):0;ev_off[s+1]=ev_off[s]+w;}
    int NEV=ev_off[NSYM];
    uint32_t *ev_cnt=calloc((size_t)NCTX*NEV,sizeof(uint32_t));
    uint32_t *ev_sym_cnt=calloc((size_t)NSYM*NEV,sizeof(uint32_t));
    uint64_t esc_cnt=0, esc_bits=0;
    for(int v=0;v<NVAR;v++)var_counts[v]=calloc((size_t)var_nctx[v]*NSYM,sizeof(uint32_t));
    uint64_t N=0, eb_sum=0, rans_q8=0;
    for(uint64_t r=0;r<c.n_reads;r++){
        const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        ReadSigma rsv=rs[r]; Pred p=pred_init(s[0],rsv.sq,rsv.mean,rsv.stdq,cfgs[r]);
        int32_t vol=0, run=0, lastsign=0; int32_t rh[4]={0,0,0,0}; int prev_eb=0;
        for(uint32_t i=1;i<n;i++){
            int32_t x=s[i]; int32_t ri=x-pred_round(&p);
            int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
            uint32_t ctx=ctx_of(&p); int eb; uint32_t ev; uint32_t sym=sym_of(ri_sym,&eb,&ev);
            N++; eb_sum+=eb;
            uint16_t fv=freq[(size_t)ctx*NSYM+sym];
            if(fv)rans_q8+=(13*256-log2t[fv]); else rans_q8+=20*256;
            if(eb<=8){ev_cnt[(size_t)ctx*NEV+ev_off[sym]+ev]++;ev_sym_cnt[(size_t)sym*NEV+ev_off[sym]+ev]++;}
            else {esc_cnt++;esc_bits+=32;}
            // variants
            int32_t a=ri<0?-ri:ri;
            int vb4 = vol < (rsv.sq>>1) ? 0 : vol < rsv.sq ? 1 : vol < (rsv.sq*2) ? 2 : 3;
            int vb8 = vol*8/(rsv.sq+1); if(vb8>7)vb8=7;
            int sg=ri<0?-1:1; if(sg==lastsign)run++; else {run=1;lastsign=sg;}
            int rb = run<2?0:run<4?1:run<8?2:3;
            int32_t a2=rh[1]<0?-rh[1]:rh[1]; int p2b=a2<6?0:a2<12?1:a2<24?2:3;
            int agb15=p.age<1?0:p.age<2?1:p.age<3?2:p.age<4?3:p.age<5?4:p.age<6?5:p.age<7?6:p.age<8?7:p.age<12?8:p.age<16?9:p.age<24?10:p.age<32?11:p.age<48?12:p.age<64?13:14;
            int64_t d=(int64_t)(p.level>>8)-p.mean; int64_t dn=(d*16*p.inv_std)>>20; int64_t dc=dn<-32?-32:dn>31?31:dn;
            int lvb12 = (int)((dc+32)*12/64); if(lvb12>11)lvb12=11;
            int peb = prev_eb>8?8:prev_eb;
            var_counts[0][(size_t)(ctx*4+vb4)*NSYM+sym]++;
            var_counts[1][(size_t)(ctx*8+vb8)*NSYM+sym]++;
            var_counts[2][(size_t)(ctx*4+rb)*NSYM+sym]++;
            var_counts[3][(size_t)(ctx*4+p2b)*NSYM+sym]++;
            var_counts[4][(size_t)(ctx*9+peb)*NSYM+sym]++;
            int32_t pa=p.prev<0?-p.prev:p.prev; int pab=pa<6?0:pa<12?1:pa<24?2:pa<48?3:4;
            int pv=p.prev<0?1:0; int s2c=p.sq<54?0:1;
            int ctx_age15=((((agb15*6+(int)S2_LV_TAB[(dc+32)&63])*5+pab)*2+pv)*2+s2c);
            int ctx_lvb12=((((((p.age<1?0:p.age<2?1:p.age<3?2:p.age<4?3:p.age<8?4:p.age<16?5:p.age<32?6:p.age<64?7:8)*12+lvb12)*5+pab)*2+pv)*2+s2c));
            var_counts[5][(size_t)ctx_age15*NSYM+sym]++;
            var_counts[6][(size_t)ctx_lvb12*NSYM+sym]++;
            var_counts[7][(size_t)((ctx*4+vb4)*4+rb)*NSYM+sym]++;
            // update
            pred_update(&p,x,ri);
            vol=(vol*7+a)>>3;
            rh[3]=rh[2];rh[2]=rh[1];rh[1]=rh[0];rh[0]=ri;
            prev_eb=eb;
        }
    }
    double h_sym=cond_entropy(counts,NCTX,NSYM,NULL);
    printf("corpus %s reads %llu samples %llu\n",path,(unsigned long long)c.n_reads,(unsigned long long)N);
    printf("H(sym|ctx1080) = %.5f b/s\n",h_sym);
    printf("rANS cost (Q8 approx) = %.5f b/s\n",(double)rans_q8/256.0/N);
    printf("E[eb] raw extra = %.5f b/s (esc %llu samples, %.5f b/s)\n",(double)eb_sum/N,(unsigned long long)esc_cnt,(double)esc_bits/N);
    // H(ev|sym) and H(ev|sym,ctx)
    double h_ev_sym=0, h_ev_symctx=0; uint64_t nev_tot=0;
    for(int s=0;s<NSYM;s++){
        int w=ev_off[s+1]-ev_off[s]; if(!w)continue;
        uint64_t tot=0; for(int e=0;e<w;e++)tot+=ev_sym_cnt[(size_t)s*NEV+ev_off[s]+e];
        if(!tot)continue; double h=0;
        for(int e=0;e<w;e++){uint32_t cc=ev_sym_cnt[(size_t)s*NEV+ev_off[s]+e];if(cc){double pp=(double)cc/tot;h-=pp*log2(pp);}}
        h_ev_sym+=h*tot; nev_tot+=tot;
    }
    for(int cc=0;cc<NCTX;cc++){
        for(int s=0;s<NSYM;s++){
            int w=ev_off[s+1]-ev_off[s]; if(!w)continue;
            uint64_t tot=0; for(int e=0;e<w;e++)tot+=ev_cnt[(size_t)cc*NEV+ev_off[s]+e];
            if(!tot)continue; double h=0;
            for(int e=0;e<w;e++){uint32_t x=ev_cnt[(size_t)cc*NEV+ev_off[s]+e];if(x){double pp=(double)x/tot;h-=pp*log2(pp);}}
            h_ev_symctx+=h*tot;
        }
    }
    h_ev_sym/=N; h_ev_symctx/=N;
    printf("H(ev|sym) = %.5f b/s ; H(ev|sym,ctx) = %.5f b/s ; H(r|ctx) = %.5f b/s\n",h_ev_sym,h_ev_symctx,h_sym+h_ev_symctx);
    for(int v=0;v<NVAR;v++){
        if(v==6)continue;
        double hv=cond_entropy(var_counts[v],var_nctx[v],NSYM,NULL);
        printf("H(sym|%-16s) = %.5f b/s (delta %.5f)\n",var_names[v],hv,hv-h_sym);
    }
    return 0;
}
