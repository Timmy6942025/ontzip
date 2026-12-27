// Kalman / adaptive-gain predictor grid search vs SCM2 predictor.
#include "common.h"
#include "s2_consts.h"
#define NCTX 1080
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
static inline uint32_t ctx_of(int32_t level,int32_t prev,uint32_t age,int32_t sq,int32_t mean,int32_t inv_std){
    int64_t d=(int64_t)(level>>8)-mean; int64_t dn=(d*16*inv_std)>>20;
    int64_t dc=dn<-32?-32:dn>31?31:dn; uint32_t lvb=S2_LV_TAB[(dc+32)&63];
    uint32_t agb=age<1?0:age<2?1:age<3?2:age<4?3:age<8?4:age<16?5:age<32?6:age<64?7:8;
    int32_t a=prev<0?-prev:prev; uint32_t pab=a<6?0:a<12?1:a<24?2:a<48?3:4;
    uint32_t pv=prev<0?1:0; uint32_t s2=sq<54?0:1;
    return ((((agb*6+lvb)*5+pab)*2+pv)*2+s2);
}
typedef struct { double q, T, alpha, p0; } KParams;
static double eval_kalman(Corpus *c, ReadSigma *rs, int stride, KParams kp, uint64_t *Nout){
    uint32_t *counts=calloc((size_t)NCTX*NSYM,sizeof(uint32_t));
    uint64_t ebsum=0, N=0;
    for(uint64_t r=0;r<c->n_reads;r+=stride){
        const int16_t *s=c->sigs[r]; uint32_t n=c->lens[r]; if(n<=1)continue;
        ReadSigma rv=rs[r]; double sigma=rv.sq/4.0; if(sigma<1)sigma=1;
        double R=sigma*sigma, Q=kp.q*R, P0=kp.p0*R, T=kp.T*sigma;
        double L=s[0], P=P0; int32_t prev=0; uint32_t age=0; int32_t inv_std=1048576/rv.stdq;
        for(uint32_t i=1;i<n;i++){
            int32_t x=s[i];
            P+=Q; double K=P/(P+R);
            int32_t pred=(int32_t)llround(L);
            int32_t ri=x-pred;
            uint32_t ctx=ctx_of((int32_t)llround(L*256.0),prev,age,rv.sq,rv.mean,inv_std);
            int eb; uint32_t sym=sym_of(ri,&eb);
            counts[(size_t)ctx*NSYM+sym]++; ebsum+=eb; N++;
            double r=(double)x-L;
            if(fabs(r)>T){ L+=kp.alpha*r; P=P0; age=0; }
            else { L+=K*r; P=(1.0-K)*P; age++; }
            prev=ri;
        }
    }
    double h=0;
    for(int cc=0;cc<NCTX;cc++){
        const uint32_t *cnt=counts+(size_t)cc*NSYM; uint64_t tot=0;
        for(int s=0;s<NSYM;s++)tot+=cnt[s];
        if(!tot)continue; double hc=0;
        for(int s=0;s<NSYM;s++)if(cnt[s]){double pp=(double)cnt[s]/tot;hc-=pp*log2(pp);}
        h+=hc*tot;
    }
    free(counts); *Nout=N; return N?h/N+(double)ebsum/N:0;
}
int main(int argc,char**argv){
    const char *path=argc>1?argv[1]:"/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    int stride=argc>2?atoi(argv[2]):8;
    Corpus c=load_corpus(path);
    ReadSigma *rs=malloc(sizeof(ReadSigma)*c.n_reads);
    for(uint64_t r=0;r<c.n_reads;r++)rs[r]=read_sigma(c.sigs[r],c.lens[r]);
    double qs[5]={0.001,0.003,0.01,0.03,0.1};
    double Ts[4]={2.0,2.5,3.0,3.5};
    double alphas[3]={0.5,0.75,1.0};
    double p0s[3]={1.0,4.0,16.0};
    double best=1e9; KParams bk={0,0,0,0};
    for(int a=0;a<5;a++)for(int b=0;b<4;b++)for(int cc=0;cc<3;cc++)for(int d=0;d<3;d++){
        KParams kp={qs[a],Ts[b],alphas[cc],p0s[d]}; uint64_t N;
        double v=eval_kalman(&c,rs,stride,kp,&N);
        if(v<best){best=v;bk=kp;}
    }
    printf("kalman best (stride %d): q=%.4f T=%.2f alpha=%.2f p0=%.1f total=%.5f\n",stride,bk.q,bk.T,bk.alpha,bk.p0,best);
    uint64_t N; double full=eval_kalman(&c,rs,1,bk,&N);
    printf("kalman full: total=%.5f (N=%llu)\n",full,(unsigned long long)N);
    return 0;
}
