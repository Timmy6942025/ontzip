// Measure actual SCM2-style table coder size for context modes / orderings on plasmid pod5 blocks.
#include "common.h"
#include "s2_consts.h"
#include "pod5_reader.h"
#define NSYM 144
#define TOT 8192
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
// binary arithmetic encoder (same as SCM2)
typedef struct { uint64_t low; uint32_t range; uint8_t cache; uint64_t cache_size; uint8_t *out; size_t len, cap; } BinEnc;
static void be_put(BinEnc *e, uint8_t b){ if(e->len>=e->cap){e->cap=e->cap?e->cap*2:65536;e->out=realloc(e->out,e->cap);} e->out[e->len++]=b; }
static void be_shift(BinEnc *e){
    if(e->low<0xFF000000ULL || e->low>0xFFFFFFFFULL){
        uint8_t temp=e->cache; uint8_t carry=(uint8_t)(e->low>>32);
        do { be_put(e,(uint8_t)(temp+carry)); temp=0xFF; e->cache_size--; } while(e->cache_size!=0);
        e->cache=(uint8_t)((e->low>>24)&255);
    }
    e->cache_size++; e->low=(e->low<<8)&0xFFFFFFFFULL;
}
static void be_init(BinEnc *e){e->low=0;e->range=0xFFFFFFFFU;e->cache=0;e->cache_size=1;e->out=NULL;e->len=0;e->cap=0;}
static void be_bit(BinEnc *e,uint32_t p0,uint32_t bit){
    uint32_t bound=(e->range>>12)*p0;
    if(bit==0){e->range=bound;} else {e->low+=bound;e->range-=bound;}
    while(e->range<0x01000000U){e->range<<=8;be_shift(e);}
}
static void be_flush(BinEnc *e){for(int i=0;i<5;i++)be_shift(e);}
static uint16_t recip_tab[1024];
static inline uint32_t model_update(uint32_t m,uint32_t bit,uint32_t limit){
    int32_t p=(int32_t)(m&0xFFFFF); uint32_t c=m>>20;
    int32_t target=bit?1048576:0; int64_t r=recip_tab[c];
    int64_t d=((int64_t)(target-p)*r+32768)>>16;
    int32_t np0=p+(int32_t)d; int32_t np=np0<1?1:np0>1048575?1048575:np0;
    uint32_t nc=c<limit?c+1:c; return (uint32_t)np|(nc<<20);
}
static inline uint32_t model_p0(uint32_t m){uint32_t p=(m&0xFFFFF)>>8; if(p<1)p=1; if(p>4095)p=4095; return 4096-p;}
static void normalize(const uint32_t *counts,int nctx,uint16_t *freq){
    uint32_t f[NSYM]; uint64_t rem[NSYM];
    for(int c=0;c<nctx;c++){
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
// chain_ref: 0 = c-1 (SCM2), 1 = parent by agb (same lvb,pab,pv,s2, agb-1), 2 = same agb,lvb,pab,pv with s2=0, 3 = same agb,lvb,pab,s2 with pv=0
static int chain_ref(int c,int nctx,int mode,int refmode){
    if(refmode==0) return c>0?c-1:-1;
    // decode components for mode 1 (360): agb5*72 + lvb*12 + pab3*4 + pv*2 + s2
    if(mode==1){
        int s2=c%2; int pv=(c/2)%2; int pab=(c/4)%3; int lvb=(c/12)%6; int agb=c/72;
        if(refmode==1){ if(agb>0) return (agb-1)*72+lvb*12+pab*4+pv*2+s2; if(lvb>0) return agb*72+(lvb-1)*12+pab*4+pv*2+s2; if(pab>0) return agb*72+lvb*12+(pab-1)*4+pv*2+s2; if(pv>0) return agb*72+lvb*12+pab*4+(pv-1)*2+s2; if(s2>0) return agb*72+lvb*12+pab*4+pv*2+(s2-1); return -1; }
        if(refmode==2){ if(s2>0) return c-1; if(pv>0) return c-2; if(pab>0) return c-4; if(lvb>0) return c-12; if(agb>0) return c-72; return -1; }
    }
    if(mode==0){
        int s2=c%2; int pv=(c/2)%2; int pab=(c/4)%5; int lvb=(c/20)%6; int agb=c/120;
        if(refmode==1){ if(agb>0) return (agb-1)*120+lvb*20+pab*4+pv*2+s2; if(lvb>0) return agb*120+(lvb-1)*20+pab*4+pv*2+s2; if(pab>0) return agb*120+lvb*20+(pab-1)*4+pv*2+s2; if(pv>0) return agb*120+lvb*20+pab*4+(pv-1)*2+s2; if(s2>0) return agb*120+lvb*20+pab*4+pv*2+(s2-1); return -1; }
        if(refmode==2){ if(s2>0) return c-1; if(pv>0) return c-2; if(pab>0) return c-4; if(lvb>0) return c-20; if(agb>0) return c-120; return -1; }
    }
    return c>0?c-1:-1;
}
static size_t table_bytes(const uint16_t *freq,int nctx,int mode,int refmode){
    BinEnc e; be_init(&e);
    uint32_t ctxm=524288;
    uint32_t *symm=malloc(sizeof(uint32_t)*NSYM*2); for(int i=0;i<NSYM*2;i++)symm[i]=524288;
    uint32_t *fm=malloc(sizeof(uint32_t)*8*5*16384); for(int i=0;i<8*5*16384;i++)fm[i]=524288;
    for(int c=0;c<nctx;c++){
        const uint16_t *fr=freq+(size_t)c*NSYM;
        uint32_t present=0; for(int s=0;s<NSYM;s++)if(fr[s]){present=1;break;}
        be_bit(&e,model_p0(ctxm),present); ctxm=model_update(ctxm,present,255);
        if(!present)continue;
        int rc=chain_ref(c,nctx,mode,refmode);
        for(int s=0;s<NSYM;s++){
            uint16_t fv=fr[s]; uint32_t bit=fv!=0;
            uint32_t rp=(rc>=0 && freq[(size_t)rc*NSYM+s]!=0)?1:0;
            int mi=s*2+rp;
            be_bit(&e,model_p0(symm[mi]),bit); symm[mi]=model_update(symm[mi],bit,255);
            if(!bit)continue;
            int rf=1; if(rc>=0){uint16_t rfv=freq[(size_t)rc*NSYM+s]; if(rfv)rf=rfv;}
            int d=(int)fv-rf; int zz0=d>=0?d*2:(-d)*2-1; uint32_t zz=zz0>16383?16383:(uint32_t)zz0;
            uint64_t fvb=rf<2?0:rf<4?1:rf<8?2:rf<16?3:4;
            uint64_t g=(uint64_t)(s*8)/NSYM;
            uint64_t node=1;
            for(int bp=13;bp>=0;bp--){
                uint32_t b=(zz>>bp)&1;
                size_t idx=(g*5+fvb)*16384+node;
                uint32_t m=fm[idx];
                be_bit(&e,model_p0(m),b); fm[idx]=model_update(m,b,31);
                node=(node<<1)|b;
            }
        }
    }
    be_flush(&e);
    size_t len=e.len; free(e.out); free(symm); free(fm); return len;
}

static size_t table_bytes_g(const uint16_t *freq,int nctx,int mode,const uint16_t *gfreq){
    BinEnc e; be_init(&e);
    uint32_t ctxm=524288;
    uint32_t *symm=malloc(sizeof(uint32_t)*NSYM*2); for(int i=0;i<NSYM*2;i++)symm[i]=524288;
    uint32_t *fm=malloc(sizeof(uint32_t)*8*5*16384); for(int i=0;i<8*5*16384;i++)fm[i]=524288;
    for(int c=0;c<nctx;c++){
        const uint16_t *fr=freq+(size_t)c*NSYM;
        const uint16_t *gr=gfreq+(size_t)c*NSYM;
        uint32_t present=0; for(int s=0;s<NSYM;s++)if(fr[s]){present=1;break;}
        be_bit(&e,model_p0(ctxm),present); ctxm=model_update(ctxm,present,255);
        if(!present)continue;
        for(int s=0;s<NSYM;s++){
            uint16_t fv=fr[s]; uint32_t bit=fv!=0;
            uint32_t rp=(gr[s]!=0)?1:0;
            int mi=s*2+rp;
            be_bit(&e,model_p0(symm[mi]),bit); symm[mi]=model_update(symm[mi],bit,255);
            if(!bit)continue;
            int rf=gr[s]?gr[s]:1;
            int d=(int)fv-rf; int zz0=d>=0?d*2:(-d)*2-1; uint32_t zz=zz0>16383?16383:(uint32_t)zz0;
            uint64_t fvb=rf<2?0:rf<4?1:rf<8?2:rf<16?3:4;
            uint64_t g=(uint64_t)(s*8)/NSYM;
            uint64_t node=1;
            for(int bp=13;bp>=0;bp--){
                uint32_t b=(zz>>bp)&1;
                size_t idx=(g*5+fvb)*16384+node;
                uint32_t m=fm[idx];
                be_bit(&e,model_p0(m),b); fm[idx]=model_update(m,b,31);
                node=(node<<1)|b;
            }
        }
    }
    be_flush(&e);
    size_t len=e.len; free(e.out); free(symm); free(fm); return len;
}
int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/Users/Timothy/ontzip/corpora/wave2/plasmid_556.pod5";
    int per_block=argc>2?atoi(argv[2]):14;
    for(int i=0;i<1024;i++) recip_tab[i]=(uint16_t)(65536/(i+2));
    char err[256]={0};
    pod5_layout *l=pod5_layout_open_path(path,err,sizeof(err));
    if(!l){fprintf(stderr,"open: %s\n",err);return 1;}
    uint64_t nb=pod5_layout_num_blobs(l);
    int nrows=0; int16_t **rows=malloc(sizeof(void*)*nb); uint32_t *lens=malloc(sizeof(uint32_t)*nb); ReadSigma *rss=malloc(sizeof(ReadSigma)*nb);
    for(uint64_t i=0;i<nb;i++){
        pod5_blob_info bi; if(pod5_layout_blob_info(l,i,&bi,err,sizeof(err))!=0)return 1;
        if(bi.samples==0)continue;
        int16_t *s=malloc((size_t)bi.samples*2);
        if(pod5_layout_blob_samples_bytes(l,i,(uint8_t*)s,(size_t)bi.samples*2,err,sizeof(err))!=(int64_t)bi.samples*2)return 1;
        rows[nrows]=s; lens[nrows]=bi.samples; rss[nrows]=read_sigma(s,bi.samples); nrows++;
    }
    pod5_layout_close(l);
    int nctxs[6]={1080,360,240,120,540,600};
    const char *names[6]={"1080","360","240","120","540","600"};
    uint32_t *gcnt[6]; for(int m=0;m<6;m++) gcnt[m]=calloc((size_t)nctxs[m]*NSYM,sizeof(uint32_t));
    // pass 1: global counts
    for(int r=0;r<nrows;r++){
        const int16_t *s=rows[r]; uint32_t n=lens[r]; ReadSigma rv=rss[r];
        Pred p=pred_init(s[0],rv.sq,rv.mean,rv.stdq,0);
        for(uint32_t j=1;j<n;j++){
            int32_t x=s[j]; int32_t ri=x-pred_round(&p);
            int64_t d=(int64_t)(p.level>>8)-p.mean; int64_t dn=(d*16*p.inv_std)>>20;
            int64_t dc=dn<-32?-32:dn>31?31:dn; int lvb=S2_LV_TAB[(dc+32)&63];
            int a9=p.age<1?0:p.age<2?1:p.age<3?2:p.age<4?3:p.age<8?4:p.age<16?5:p.age<32?6:p.age<64?7:8;
            int a5=a9<4?a9:4;
            int32_t pa=p.prev<0?-p.prev:p.prev; int pab5=pa<6?0:pa<12?1:pa<24?2:pa<48?3:4;
            int pab3=pa<8?0:pa<24?1:2;
            int pv=p.prev<0?1:0; int s2=p.sq<54?0:1;
            int lvb4=lvb<2?0:lvb<4?1:lvb<5?2:3;
            uint32_t sym=sym_of(ri);
            gcnt[0][(size_t)(((((a9*6+lvb)*5+pab5)*2+pv)*2+s2))*NSYM+sym]++;
            gcnt[1][(size_t)(((((a5*6+lvb)*3+pab3)*2+pv)*2+s2))*NSYM+sym]++;
            gcnt[2][(size_t)(((((a5*4+lvb4)*3+pab3)*2+pv)*2+s2))*NSYM+sym]++;
            gcnt[3][(size_t)(((((a5*4+lvb4)*3+pab3)*2+pv)))*NSYM+sym]++;
            gcnt[4][(size_t)(((((a9*6+lvb)*5+pab5)*2+pv)))*NSYM+sym]++;
            gcnt[5][(size_t)(((((a5*6+lvb)*5+pab5)*2+pv)*2+s2))*NSYM+sym]++;
            pred_update(&p,x,ri);
        }
    }
    uint16_t *gfreq[6];
    for(int m=0;m<6;m++){ gfreq[m]=malloc(sizeof(uint16_t)*nctxs[m]*NSYM); normalize(gcnt[m],nctxs[m],gfreq[m]); }
    uint64_t tsum[6][4]={{0}}; int nblocks=0;
    for(int b0=0;b0<nrows;b0+=per_block){
        int b1=b0+per_block; if(b1>nrows)b1=nrows; nblocks++;
        uint32_t *cnt[6]; for(int m=0;m<6;m++) cnt[m]=calloc((size_t)nctxs[m]*NSYM,sizeof(uint32_t));
        for(int r=b0;r<b1;r++){
            const int16_t *s=rows[r]; uint32_t n=lens[r]; ReadSigma rv=rss[r];
            Pred p=pred_init(s[0],rv.sq,rv.mean,rv.stdq,0);
            for(uint32_t j=1;j<n;j++){
                int32_t x=s[j]; int32_t ri=x-pred_round(&p);
                int64_t d=(int64_t)(p.level>>8)-p.mean; int64_t dn=(d*16*p.inv_std)>>20;
                int64_t dc=dn<-32?-32:dn>31?31:dn; int lvb=S2_LV_TAB[(dc+32)&63];
                int a9=p.age<1?0:p.age<2?1:p.age<3?2:p.age<4?3:p.age<8?4:p.age<16?5:p.age<32?6:p.age<64?7:8;
                int a5=a9<4?a9:4;
                int32_t pa=p.prev<0?-p.prev:p.prev; int pab5=pa<6?0:pa<12?1:pa<24?2:pa<48?3:4;
                int pab3=pa<8?0:pa<24?1:2;
                int pv=p.prev<0?1:0; int s2=p.sq<54?0:1;
                int lvb4=lvb<2?0:lvb<4?1:lvb<5?2:3;
                uint32_t sym=sym_of(ri);
                cnt[0][(size_t)(((((a9*6+lvb)*5+pab5)*2+pv)*2+s2))*NSYM+sym]++;
                cnt[1][(size_t)(((((a5*6+lvb)*3+pab3)*2+pv)*2+s2))*NSYM+sym]++;
                cnt[2][(size_t)(((((a5*4+lvb4)*3+pab3)*2+pv)*2+s2))*NSYM+sym]++;
                cnt[3][(size_t)(((((a5*4+lvb4)*3+pab3)*2+pv)))*NSYM+sym]++;
                cnt[4][(size_t)(((((a9*6+lvb)*5+pab5)*2+pv)))*NSYM+sym]++;
                cnt[5][(size_t)(((((a5*6+lvb)*5+pab5)*2+pv)*2+s2))*NSYM+sym]++;
                pred_update(&p,x,ri);
            }
        }
        for(int m=0;m<6;m++){
            uint16_t *freq=malloc(sizeof(uint16_t)*nctxs[m]*NSYM);
            normalize(cnt[m],nctxs[m],freq);
            tsum[m][0]+=table_bytes(freq,nctxs[m],m,0);
            tsum[m][1]+=table_bytes(freq,nctxs[m],m,1);
            tsum[m][2]+=table_bytes(freq,nctxs[m],m,2);
            tsum[m][3]+=table_bytes_g(freq,nctxs[m],m,gfreq[m]);
            free(freq); free(cnt[m]);
        }
    }
    printf("rows %d blocks %d per_block %d\n",nrows,nblocks,per_block);
    for(int m=0;m<6;m++){
        printf("mode %-4s nctx=%4d table avg: c-1=%6.0f parent=%6.0f s2pv=%6.0f global=%6.0f B  total MB global=%.2f\n",
            names[m],nctxs[m],(double)tsum[m][0]/nblocks,(double)tsum[m][1]/nblocks,(double)tsum[m][2]/nblocks,(double)tsum[m][3]/nblocks,(double)tsum[m][3]/1e6);
    }
    return 0;
}
