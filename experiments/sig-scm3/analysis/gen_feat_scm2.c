// Generate SCM2-feature dataset (float16) + symbols for MLX neural training.
#include "common.h"
#include "s2_consts.h"
#include "pod5_load.h"
#define NCTX 1080
#define NSYM 144
#define TOT 8192
#define NCFG 16
#define SUB 32768
#define NF 70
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
static inline float clipf(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
static inline uint16_t f2h(float f){ // IEEE half conversion (round-to-nearest)
    uint32_t x; memcpy(&x,&f,4);
    uint32_t sign=(x>>16)&0x8000; int32_t exp=((x>>23)&0xff)-127+15; uint32_t mant=x&0x7fffff;
    if(exp<=0){ if(exp<-10) return (uint16_t)sign; mant=(mant|0x800000)>>(1-exp); return (uint16_t)(sign+((mant+0x1000)>>13)); }
    if(exp>=31) return (uint16_t)(sign|0x7c00);
    uint32_t h=sign|((uint32_t)exp<<10)|((mant+0x1000)>>13);
    return (uint16_t)h;
}
static void write_file(const char *path,const void *data,size_t bytes){
    FILE *f=fopen(path,"wb"); if(!f){perror(path);exit(1);}
    if(fwrite(data,1,bytes,f)!=bytes){perror("write");exit(1);} fclose(f);
}
int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    const char *prefix=argc>2?argv[2]:"/tmp/w3s1/feat/tr";
    int r0=argc>3?atoi(argv[3]):0;
    int r1=argc>4?atoi(argv[4]):40;
    int stride=argc>5?atoi(argv[5]):1;
    Corpus c=(strstr(path,".pod5")?load_pod5_corpus(path):load_corpus(path));
    if(r1>(int)c.n_reads)r1=(int)c.n_reads;
    // global config selection as SCM2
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
    size_t cap=0;
    for(int r=r0;r<r1;r+=stride) cap += c.lens[r]>1?c.lens[r]-1:0;
    uint16_t *feat=malloc(sizeof(uint16_t)*cap*NF);
    uint8_t *sym=malloc(cap), *ebs=malloc(cap), *psym=malloc(cap);
    uint16_t *ctxs=malloc(sizeof(uint16_t)*cap);
    int16_t *res=malloc(sizeof(int16_t)*cap);
    size_t pos=0;
    for(int r=r0;r<r1;r+=stride){
        const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        ReadSigma rv=rs[r]; int cfg=cfgs[r];
        Pred p=pred_init(s[0],rv.sq,rv.mean,rv.stdq,cfg);
        int32_t rh[16]={0}, xh[16]; for(int k=0;k<16;k++)xh[k]=s[0];
        int32_t vol=0, volf=0, vols=0, run=0, lastsign=0;
        int32_t since48=1000,since32=1000,since64=1000;
        double ema_f=s[0], ema_s=s[0];
        int prev_eb=0, prev_sym=0;
        for(uint32_t i=1;i<n;i++){
            int32_t x=s[i]; int32_t pred=pred_round(&p); int32_t ri=x-pred;
            int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
            uint32_t ctx=ctx_of(&p); int eb; uint32_t sy=sym_of(ri_sym,&eb);
            float f[NF]; int fi=0;
            double lvl=(double)(p.level>>8);
            double dn=((lvl-p.mean)*16.0*p.inv_std)/1048576.0;
            f[fi++]=clipf((float)(dn/32.0),-4,4);
            f[fi++]=(float)(log2(p.age+1.0)/6.0);
            f[fi++]=p.sq/64.0f; f[fi++]=rv.stdq/128.0f;
            f[fi++]=p.T/64.0f; f[fi++]=p.ramp/32.0f; f[fi++]=p.km/256.0f; f[fi++]=p.ar1/256.0f; f[fi++]=p.rst/32.0f; f[fi++]=p.k0m/256.0f;
            for(int k=0;k<8;k++) f[fi++]=clipf(rh[k]/64.0f,-8,8);
            f[fi++]=clipf((rh[0]<0?-rh[0]:rh[0])/64.0f,0,8);
            f[fi++]=rh[0]<0?1.0f:0.0f;
            f[fi++]=clipf((rh[0]-rh[1])/64.0f,-8,8);
            f[fi++]=clipf(vol/64.0f,0,8);
            f[fi++]=clipf(volf/64.0f,0,8);
            f[fi++]=clipf(vols/64.0f,0,8);
            double ms8=0,ms16=0; for(int k=0;k<8;k++)ms8+=(double)rh[k]*rh[k]; for(int k=0;k<16;k++)ms16+=(double)rh[k]*rh[k];
            f[fi++]=clipf((float)(sqrt(ms8/8.0)/64.0),0,8);
            f[fi++]=clipf((float)(sqrt(ms16/16.0)/64.0),0,8);
            f[fi++]=clipf((rh[0]+rh[1]+rh[2]+rh[3])/256.0f,-8,8);
            int32_t m4=0; for(int k=0;k<4;k++){int32_t a=rh[k]<0?-rh[k]:rh[k];if(a>m4)m4=a;}
            f[fi++]=clipf(m4/64.0f,0,8);
            f[fi++]=(float)(log2(since48+1.0)/6.0);
            f[fi++]=(float)(log2(since32+1.0)/6.0);
            f[fi++]=(float)(log2(since64+1.0)/6.0);
            f[fi++]=run/8.0f;
            for(int k=0;k<16;k++) f[fi++]=clipf((xh[k]-pred)/64.0f,-8,8);
            f[fi++]=clipf((float)((xh[0]-2*xh[1]+xh[2])/64.0),-8,8);
            f[fi++]=clipf((float)((xh[0]-xh[1])/64.0),-8,8);
            f[fi++]=clipf(((float)ema_s-pred)/64.0f,-8,8);
            f[fi++]=clipf(((float)ema_f-pred)/64.0f,-8,8);
            f[fi++]=clipf(((float)ema_s-p.mean)/64.0f,-8,8);
            f[fi++]=(float)(i&3)/4.0f;
            f[fi++]=(float)(i&7)/8.0f;
            f[fi++]=clipf((float)((lvl-ema_s)/64.0),-8,8);
            f[fi++]=prev_eb/8.0f;
            f[fi++]=(float)(p.age<4?p.age:4)/4.0f;
            for(int k=0;k<8;k++) f[fi++]=clipf((xh[k]-p.mean)/(float)(rv.stdq+1),-8,8);
            f[fi++]=cfg/16.0f;
            f[fi++]=(float)(p.age<32?p.age:32)/32.0f;
            f[fi++]=clipf((xh[0]+xh[1]+xh[2]+xh[3]-4*pred)/256.0f,-8,8);
            f[fi++]=clipf((xh[0]+xh[1]+xh[2]+xh[3]+xh[4]+xh[5]+xh[6]+xh[7]-8*pred)/512.0f,-8,8);
            if(fi!=NF){fprintf(stderr,"fi=%d\n",fi);return 1;}
            for(int k=0;k<NF;k++) feat[pos*NF+k]=f2h(f[k]);
            sym[pos]=(uint8_t)sy; ebs[pos]=(uint8_t)eb; psym[pos]=(uint8_t)prev_sym; ctxs[pos]=(uint16_t)ctx; res[pos]=(int16_t)ri;
            pos++;
            pred_update(&p,x,ri);
            int32_t a=ri<0?-ri:ri;
            vol=(vol*7+a)>>3; volf=(volf*3+a+2)>>2; vols=(vols*31+a+16)>>5;
            if(a>48)since48=0;else if(since48<1000)since48++;
            if(a>32)since32=0;else if(since32<1000)since32++;
            if(a>64)since64=0;else if(since64<1000)since64++;
            int sg=ri<0?-1:1; if(sg==lastsign)run++; else {run=1;lastsign=sg;}
            for(int k=15;k>0;k--){rh[k]=rh[k-1];xh[k]=xh[k-1];} rh[0]=ri; xh[0]=x;
            ema_f=ema_f*0.75+x*0.25; ema_s=ema_s*0.98+x*0.02;
            prev_eb=eb; prev_sym=sy;
        }
    }
    char fn[512];
    snprintf(fn,sizeof(fn),"%s_feat.bin",prefix); write_file(fn,feat,sizeof(uint16_t)*pos*NF);
    snprintf(fn,sizeof(fn),"%s_sym.bin",prefix); write_file(fn,sym,pos);
    snprintf(fn,sizeof(fn),"%s_eb.bin",prefix); write_file(fn,ebs,pos);
    snprintf(fn,sizeof(fn),"%s_psym.bin",prefix); write_file(fn,psym,pos);
    snprintf(fn,sizeof(fn),"%s_ctx.bin",prefix); write_file(fn,ctxs,sizeof(uint16_t)*pos);
    snprintf(fn,sizeof(fn),"%s_res.bin",prefix); write_file(fn,res,sizeof(int16_t)*pos);
    printf("wrote %zu samples x %d features to %s_*.bin\n",pos,NF,prefix);
    return 0;
}
