// Literature prototype: corpus-level shared tables, global-prior online adaptation,
// and PAQ-style SSE/APM calibration on the SCM2 signal model.
// Usage: sig_models <corpus.ontr> [block_samples=4194304]
#include "common.h"
#include "s2_consts.h"

#define NCTX 1080
#define NSYM 144
#define TOT 8192
#define NCFG 16
#define SUB 32768
#define NAPM_BUCKETS 18
#define NAPM_BINS 33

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
static inline uint32_t ctx_of(const Pred *p,int *agb_o,int *s2_o){
    int64_t d=(int64_t)(p->level>>8)-p->mean; int64_t dn=(d*16*p->inv_std)>>20;
    int64_t dc=dn<-32?-32:dn>31?31:dn; uint32_t lvb=S2_LV_TAB[(dc+32)&63];
    uint32_t agb=p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<8?4:p->age<16?5:p->age<32?6:p->age<64?7:8;
    int32_t a=p->prev<0?-p->prev:p->prev; uint32_t pab=a<6?0:a<12?1:a<24?2:a<48?3:4;
    uint32_t pv=p->prev<0?1:0; uint32_t s2=p->sq<54?0:1;
    if(agb_o)*agb_o=(int)agb; if(s2_o)*s2_o=(int)s2;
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
static void normalize(const uint32_t *counts,uint16_t *freq,uint32_t nctx){
    uint32_t f[NSYM]; uint64_t rem[NSYM];
    for(uint32_t c=0;c<nctx;c++){
        const uint32_t *cnt=counts+(size_t)c*NSYM; uint64_t total=0; uint32_t nz=0;
        for(int s=0;s<NSYM;s++)if(cnt[s]){total+=cnt[s];nz++;}
        if(!total){for(int s=0;s<NSYM;s++){freq[(size_t)c*NSYM+s]=0;}continue;}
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
        uint32_t ctx=ctx_of(&p,NULL,NULL); int eb; uint32_t ev; uint32_t sym=sym_of(ri_sym,&eb,&ev);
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
        uint32_t ctx=ctx_of(&p,NULL,NULL); int eb; uint32_t ev; uint32_t sym=sym_of(ri_sym,&eb,&ev);
        counts[(size_t)ctx*NSYM+sym]++;
        pred_update(&p,x,ri);
    }
}


#define NCLUST_MAX 16
typedef struct { const char *name; int K; uint32_t *cid; uint32_t *counts; uint16_t *freq; } Clustering;

static void assign_quantile(Clustering *cl, const double *key, uint64_t n_reads, int K){
    // sort read indices by key, split into K equal-count groups
    uint64_t *idx=malloc(sizeof(uint64_t)*n_reads);
    for(uint64_t i=0;i<n_reads;i++)idx[i]=i;
    // simple insertion? n_reads <= 1000; use qsort with global key
    // implement via qsort_r not portable; use simple selection sort for n<=1000
    for(uint64_t i=0;i<n_reads;i++)for(uint64_t j=i+1;j<n_reads;j++)if(key[idx[j]]<key[idx[i]]){uint64_t t=idx[i];idx[i]=idx[j];idx[j]=t;}
    cl->K=K; cl->cid=calloc(n_reads,sizeof(uint32_t));
    for(uint64_t r=0;r<n_reads;r++)cl->cid[idx[r]]=(uint32_t)((r*K)/n_reads);
    free(idx);
}
static void assign_pair(Clustering *cl, const double *k1, const double *k2, uint64_t n_reads, int K){
    uint64_t *idx=malloc(sizeof(uint64_t)*n_reads);
    for(uint64_t i=0;i<n_reads;i++)idx[i]=i;
    for(uint64_t i=0;i<n_reads;i++)for(uint64_t j=i+1;j<n_reads;j++){
        uint64_t a=idx[i],b=idx[j];
        if(k1[b]<k1[a] || (k1[b]==k1[a] && k2[b]<k2[a])){uint64_t t=idx[i];idx[i]=idx[j];idx[j]=t;}
    }
    cl->K=K; cl->cid=calloc(n_reads,sizeof(uint32_t));
    for(uint64_t r=0;r<n_reads;r++)cl->cid[idx[r]]=(uint32_t)((r*K)/n_reads);
    free(idx);
}
static void assign_cfg(Clustering *cl, const uint8_t *cfgs, uint64_t n_reads){
    int map[256]; for(int i=0;i<256;i++)map[i]=-1; int K=0;
    cl->cid=calloc(n_reads,sizeof(uint32_t));
    for(uint64_t r=0;r<n_reads;r++){int c=cfgs[r]; if(map[c]<0)map[c]=K++; cl->cid[r]=(uint32_t)map[c];}
    cl->K=K;
}
int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"<repo>/corpora/signal_subset.ontr";
    uint32_t block_samples=argc>2?(uint32_t)strtoul(argv[2],NULL,10):4194304u;
    Corpus c=load_corpus(path);
    uint16_t *log2t=calloc(TOT+1,sizeof(uint16_t));
    for(int f=2;f<=TOT;f++)log2t[f]=log2_fix(f);
    ReadSigma *rs=malloc(sizeof(ReadSigma)*c.n_reads);
    uint8_t *cfgs=calloc(c.n_reads,1);
    for(uint64_t r=0;r<c.n_reads;r++)rs[r]=read_sigma(c.sigs[r],c.lens[r]);
    uint32_t *gcounts=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    uint16_t *gfreq=calloc((size_t)NCTX*NSYM,sizeof(uint16_t));
    for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],0,gcounts);
    normalize(gcounts,gfreq,NCTX);
    for(int it=0;it<2;it++){
        for(uint64_t r=0;r<c.n_reads;r++){
            uint32_t n=c.lens[r]; if(n<=1)continue;
            uint32_t nn=n>SUB?SUB:n; uint64_t best=~0ULL; int bc=0;
            for(int ci=0;ci<NCFG;ci++){uint64_t cost=eval_cfg(c.sigs[r],nn,rs[r],ci,gfreq,log2t);if(cost<best){best=cost;bc=ci;}}
            cfgs[r]=(uint8_t)bc;
        }
        memset(gcounts,0,(size_t)NCTX*NSYM*sizeof(uint32_t));
        for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],gcounts);
        normalize(gcounts,gfreq,NCTX);
    }
    uint32_t *read_block=malloc(sizeof(uint32_t)*c.n_reads);
    uint32_t nblocks=0; uint64_t acc=0;
    for(uint64_t r=0;r<c.n_reads;r++){read_block[r]=nblocks; acc+=c.lens[r]; if(acc>=block_samples){nblocks++;acc=0;}}
    if(acc>0)nblocks++; if(nblocks==0)nblocks=1;
    uint32_t *bcounts=calloc((size_t)nblocks*NCTX*NSYM,sizeof(uint32_t));
    memset(gcounts,0,(size_t)NCTX*NSYM*sizeof(uint32_t));
    uint64_t N=0;
    for(uint64_t r=0;r<c.n_reads;r++){
        uint32_t b=read_block[r];
        collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],bcounts+(size_t)b*NCTX*NSYM);
        collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],gcounts);
        N+=c.lens[r]>1?c.lens[r]-1:0;
    }
    normalize(gcounts,gfreq,NCTX);
    uint16_t *bfreq=calloc((size_t)nblocks*NCTX*NSYM,sizeof(uint16_t));
    for(uint32_t b=0;b<nblocks;b++)normalize(bcounts+(size_t)b*NCTX*NSYM,bfreq+(size_t)b*NCTX*NSYM,NCTX);
    // clusterings
    double *sq=malloc(sizeof(double)*c.n_reads), *mean=malloc(sizeof(double)*c.n_reads), *stdq=malloc(sizeof(double)*c.n_reads);
    for(uint64_t r=0;r<c.n_reads;r++){sq[r]=rs[r].sq; mean[r]=rs[r].mean; stdq[r]=rs[r].stdq;}
    Clustering cls[6]; memset(cls,0,sizeof(cls));
    cls[0].name="sq_q4"; assign_quantile(&cls[0],sq,c.n_reads,4);
    cls[1].name="sq_q8"; assign_quantile(&cls[1],sq,c.n_reads,8);
    cls[2].name="sqmean_q8"; assign_pair(&cls[2],sq,mean,c.n_reads,8);
    cls[3].name="sqmean_q16"; assign_pair(&cls[3],sq,mean,c.n_reads,16);
    cls[4].name="cfg"; assign_cfg(&cls[4],cfgs,c.n_reads);
    cls[5].name="stdq_q8"; assign_quantile(&cls[5],stdq,c.n_reads,8);
    int ncl=5; // cfg may have up to 16 clusters
    for(int k=0;k<ncl;k++){
        int K=cls[k].K;
        cls[k].counts=calloc((size_t)K*NCTX*NSYM,sizeof(uint32_t));
        cls[k].freq=calloc((size_t)K*NCTX*NSYM,sizeof(uint16_t));
        for(uint64_t r=0;r<c.n_reads;r++)collect(c.sigs[r],c.lens[r],rs[r],cfgs[r],cls[k].counts+(size_t)cls[k].cid[r]*NCTX*NSYM);
        for(int q=0;q<K;q++)normalize(cls[k].counts+(size_t)q*NCTX*NSYM,cls[k].freq+(size_t)q*NCTX*NSYM,NCTX);
    }
    uint64_t cost_blk=0, cost_glob=0, cost_cl[6]; memset(cost_cl,0,sizeof(cost_cl));
    for(uint64_t r=0;r<c.n_reads;r++){
        const int16_t *s=c.sigs[r]; uint32_t n=c.lens[r]; if(n<=1)continue;
        uint32_t b=read_block[r];
        Pred p=pred_init(s[0],rs[r].sq,rs[r].mean,rs[r].stdq,cfgs[r]);
        for(uint32_t i=1;i<n;i++){
            int32_t x=s[i]; int32_t ri=x-pred_round(&p);
            int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
            uint32_t ctx=ctx_of(&p,NULL,NULL); int eb; uint32_t ev; uint32_t sym=sym_of(ri_sym,&eb,&ev);
            uint16_t fv_b=bfreq[(size_t)b*NCTX*NSYM+(size_t)ctx*NSYM+sym];
            uint16_t fv_g=gfreq[(size_t)ctx*NSYM+sym];
            cost_blk += (fv_b?(13*256-log2t[fv_b]):(20*256)) + (uint64_t)eb*256;
            cost_glob += (fv_g?(13*256-log2t[fv_g]):(20*256)) + (uint64_t)eb*256;
            for(int k=0;k<ncl;k++){
                uint32_t q=cls[k].cid[r];
                uint16_t fv=cls[k].freq[(size_t)q*NCTX*NSYM+(size_t)ctx*NSYM+sym];
                cost_cl[k] += (fv?(13*256-log2t[fv]):(20*256)) + (uint64_t)eb*256;
            }
            pred_update(&p,x,ri);
        }
    }
    printf("corpus %s reads %llu samples %llu blocks %u (block_samples %u)\n",path,(unsigned long long)c.n_reads,(unsigned long long)N,nblocks,block_samples);
    printf("per-block static : %.5f b/s  (%.0f B stream, %u tables)\n",(double)cost_blk/256.0/N,(double)cost_blk/256.0,nblocks);
    printf("global static    : %.5f b/s  (%.0f B stream, 1 table)\n",(double)cost_glob/256.0/N,(double)cost_glob/256.0);
    for(int k=0;k<ncl;k++)
        printf("cluster %-12s: %.5f b/s  (%.0f B stream, %d tables)\n",cls[k].name,(double)cost_cl[k]/256.0/N,(double)cost_cl[k]/256.0,cls[k].K);
    // delta-table stats: block freq vs global freq
    uint64_t nz_full=0, nz_delta=0, tot_entries=(uint64_t)nblocks*NCTX*NSYM;
    double h_full=0, h_delta=0; uint64_t cnt_full[8193]; memset(cnt_full,0,sizeof(cnt_full));
    // delta range -8192..8192 -> index +8192
    uint32_t *dcnt=calloc(16385,sizeof(uint32_t));
    for(uint32_t b=0;b<nblocks;b++)for(size_t e=0;e<(size_t)NCTX*NSYM;e++){
        uint16_t fb=bfreq[(size_t)b*NCTX*NSYM+e], fg=gfreq[e];
        if(fb){nz_full++; cnt_full[fb]++;}
        int d=(int)fb-(int)fg;
        if(d!=0){nz_delta++; dcnt[d+8192]++;}
    }
    for(int i=0;i<=8192;i++)if(cnt_full[i]){double p=(double)cnt_full[i]/nz_full;h_full-=p*log2(p);}
    for(int i=0;i<16385;i++)if(dcnt[i]){double p=(double)dcnt[i]/nz_delta;h_delta-=p*log2(p);}
    printf("table stats: entries %llu, nonzero full %llu (%.1f%%), nonzero delta %llu (%.1f%%)\n",(unsigned long long)tot_entries,(unsigned long long)nz_full,100.0*nz_full/tot_entries,(unsigned long long)nz_delta,100.0*nz_delta/tot_entries);
    printf("  H(freq value)=%.3f bits/nz, H(delta value)=%.3f bits/nzdelta; projected full %.1f KB/block, delta %.1f KB/block\n",h_full,h_delta,nz_full*h_full/8.0/1024.0/nblocks,nz_delta*h_delta/8.0/1024.0/nblocks);
    return 0;
}
