// Coarser context sets: per-block entropy + estimated table cost on plasmid pod5 rows.
#include "common.h"
#include "s2_consts.h"
#include "pod5_reader.h"
#define NSYM 144
#define NVAR 10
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
static const char *names[NVAR]={"full1080","drop_s2_540","agb5_600","agb5_lvb4_pab3_240","agb5_lvb4_pab3_nos2_120","agb9_lvb6_pab3_648","agb5_lvb6_pab3_360","agb5_lvb4_pab5_400","agb9_lvb4_pab3_432","agb5_lvb4_pab3_s2_240"};
static int nctxs[NVAR]={1080,540,600,240,120,648,360,400,432,240};
static inline int agb9(uint32_t age){return age<1?0:age<2?1:age<3?2:age<4?3:age<8?4:age<16?5:age<32?6:age<64?7:8;}
static inline int agb5(uint32_t age){return age<1?0:age<2?1:age<4?2:age<8?3:4;}
int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/Users/Timothy/ontzip/corpora/wave2/plasmid_556.pod5";
    int per_block=argc>2?atoi(argv[2]):14;
    int nrows=0; int16_t **rows=NULL; uint32_t *lens=NULL; ReadSigma *rss=NULL;
    if(strstr(path,".ontr")){
        Corpus c=load_corpus(path);
        nrows=(int)c.n_reads; rows=c.sigs; lens=c.lens; rss=malloc(sizeof(ReadSigma)*nrows);
        for(int i=0;i<nrows;i++) rss[i]=read_sigma(rows[i],lens[i]);
    } else {
        char err[256]={0};
        pod5_layout *l=pod5_layout_open_path(path,err,sizeof(err));
        if(!l){fprintf(stderr,"open: %s\n",err);return 1;}
        uint64_t nb=pod5_layout_num_blobs(l);
        rows=malloc(sizeof(void*)*nb); lens=malloc(sizeof(uint32_t)*nb); rss=malloc(sizeof(ReadSigma)*nb);
        for(uint64_t i=0;i<nb;i++){
            pod5_blob_info bi; if(pod5_layout_blob_info(l,i,&bi,err,sizeof(err))!=0)return 1;
            if(bi.samples==0)continue;
            int16_t *s=malloc((size_t)bi.samples*2);
            if(pod5_layout_blob_samples_bytes(l,i,(uint8_t*)s,(size_t)bi.samples*2,err,sizeof(err))!=(int64_t)bi.samples*2)return 1;
            rows[nrows]=s; lens[nrows]=bi.samples; rss[nrows]=read_sigma(s,bi.samples); nrows++;
        }
        pod5_layout_close(l);
    }
    uint64_t *tot_bits=calloc(NVAR,sizeof(uint64_t)); uint64_t N=0, ebsum=0; int nblocks=0;
    uint32_t *cnt=calloc((size_t)1080*NSYM,sizeof(uint32_t));
    for(int b0=0;b0<nrows;b0+=per_block){
        int b1=b0+per_block; if(b1>nrows)b1=nrows; nblocks++;
        // accumulate counts per variant for this block: use full 1080 array for each variant? allocate per variant
        uint32_t *vcnt[NVAR]; for(int v=0;v<NVAR;v++) vcnt[v]=calloc((size_t)nctxs[v]*NSYM,sizeof(uint32_t));
        for(int r=b0;r<b1;r++){
            const int16_t *s=rows[r]; uint32_t n=lens[r]; ReadSigma rv=rss[r];
            Pred p=pred_init(s[0],rv.sq,rv.mean,rv.stdq,0);
            for(uint32_t j=1;j<n;j++){
                int32_t x=s[j]; int32_t ri=x-pred_round(&p);
                int32_t ri_sym=p.ar1?ri-((p.prev_ri*p.ar1)>>8):ri;
                int64_t d=(int64_t)(p.level>>8)-p.mean; int64_t dn=(d*16*p.inv_std)>>20;
                int64_t dc=dn<-32?-32:dn>31?31:dn; int lvb=S2_LV_TAB[(dc+32)&63];
                int a9=agb9(p.age), a5=agb5(p.age);
                int32_t pa=p.prev<0?-p.prev:p.prev; int pab5=pa<6?0:pa<12?1:pa<24?2:pa<48?3:4;
                int pab3=pa<8?0:pa<24?1:2;
                int pv=p.prev<0?1:0; int s2=p.sq<54?0:1;
                int lvb4=lvb<2?0:lvb<4?1:lvb<5?2:3;
                int eb; uint32_t sym=sym_of(ri_sym,&eb);
                uint32_t idx[NVAR];
                idx[0]=((((a9*6+lvb)*5+pab5)*2+pv)*2+s2);
                idx[1]=((((a9*6+lvb)*5+pab5)*2+pv));
                idx[2]=((((a5*6+lvb)*5+pab5)*2+pv)*2+s2);
                idx[3]=((((a5*4+lvb4)*3+pab3)*2+pv)*2+s2);
                idx[4]=((((a5*4+lvb4)*3+pab3)*2+pv));
                idx[5]=((((a9*6+lvb)*3+pab3)*2+pv)*2+s2);
                idx[6]=((((a5*6+lvb)*3+pab3)*2+pv)*2+s2);
                idx[7]=((((a5*4+lvb4)*5+pab5)*2+pv)*2+s2);
                idx[8]=((((a9*4+lvb4)*3+pab3)*2+pv)*2+s2);
                idx[9]=((((a5*4+lvb4)*3+pab3)*2+pv)*2+s2);
                for(int v=0;v<NVAR;v++) vcnt[v][(size_t)idx[v]*NSYM+sym]++;
                ebsum+=eb; N++;
                pred_update(&p,x,ri);
            }
        }
        for(int v=0;v<NVAR;v++){
            double h=0; uint64_t totn=0;
            for(int c=0;c<nctxs[v];c++){
                const uint32_t *cc=vcnt[v]+(size_t)c*NSYM; uint64_t tot=0;
                for(int s=0;s<NSYM;s++)tot+=cc[s];
                if(!tot)continue; double hc=0;
                for(int s=0;s<NSYM;s++)if(cc[s]){double pp=(double)cc[s]/tot;hc-=pp*log2(pp);}
                h+=hc*tot; totn+=tot;
            }
            tot_bits[v]+=(uint64_t)(h*1000.0); // milli-bits
            free(vcnt[v]);
        }
    }
    printf("rows %d blocks %d samples %llu\n",nrows,nblocks,(unsigned long long)N);
    for(int v=0;v<NVAR;v++){
        double h=(double)tot_bits[v]/1000.0/N;
        double eb=(double)ebsum/N;
        double tbl_est=(double)nblocks*nctxs[v]*31.0*8.0/N; // 31 B/ctx estimate
        printf("%-26s nctx=%4d H=%.5f eb=%.5f streams=%.5f tbl_est=%.5f total=%.5f (tbl %.2f MB)\n",names[v],nctxs[v],h,eb,h+eb,tbl_est,h+eb+tbl_est,(double)nblocks*nctxs[v]*31.0/1e6);
    }
    return 0;
}
