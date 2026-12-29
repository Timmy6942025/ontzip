// Length model context mixing experiments on GIAB.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "cost_tab.h"
#define COUNT_LIMIT 1024
static uint32_t recip_tab[COUNT_LIMIT+8];
static void init_recip(void){ for(int i=0;i<COUNT_LIMIT+4;i++) recip_tab[i]=(uint32_t)((1u<<24)/(2u*(uint32_t)i+2u)); }
static inline uint32_t model_prob(const uint32_t *counts, uint64_t idx){
    uint32_t c=counts[idx]; uint32_t n0=c&0xFFFFu, n1=c>>16; uint32_t n=n0+n1;
    uint32_t p1=(uint32_t)((((uint64_t)(2u*n1+1u))*recip_tab[n])>>12);
    int p0=4096-(int)p1; if(p0<1)p0=1; else if(p0>4095)p0=4095; return (uint32_t)p0;
}
static inline void model_update(uint32_t *counts, uint64_t idx, int bit){
    uint32_t c=counts[idx]; uint32_t n0=c&0xFFFFu, n1=c>>16;
    uint32_t a=n0+(bit==0), b=n1+(bit==1);
    if(a+b>=COUNT_LIMIT) counts[idx]=((a+1)>>1)|(((b+1)>>1)<<16); else counts[idx]=a|(b<<16);
}
static inline uint64_t zigzag(int64_t v){ return ((uint64_t)(v<<1)) ^ ((uint64_t)(v>>63)); }
static inline uint32_t bit_length(uint64_t u){ uint32_t b=0; while(u){b++;u>>=1;} return b; }
static inline uint32_t min_u(uint32_t a,uint32_t b){ return a<b?a:b; }
static uint64_t g_cost=0;
static inline void enc_bit(uint32_t p, int bit){ g_cost += COST_TAB[bit==0?p:4096-p]; }
static float squash(float x){ return 4096.0f/(1.0f+expf(-x)); }
static inline uint32_t hash32(uint32_t x){ x ^= x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16; return x; }
static int64_t nlines; static uint32_t *rlens,*alens,*cid;
static void load(const char *path){
    FILE *f=fopen(path,"r"); if(!f){perror("open");exit(1);}
    size_t cap=6000000; rlens=malloc(cap*4); alens=malloc(cap*4); cid=malloc(cap*4);
    char *line=malloc(1<<20); nlines=0; int nchrom=0; char cnames[64][64];
    while(fgets(line,1<<20,f)){
        char *p0=line; char *t1=strchr(p0,'\t'); if(!t1) continue; *t1=0; char *p1=t1+1;
        char *t2=strchr(p1,'\t'); *t2=0; char *p2=t2+1;
        char *t3=strchr(p2,'\t'); if(!t3) continue; *t3=0; char *p3=t3+1;
        char *t4=strchr(p3,'\t'); if(!t4) continue; *t4=0; char *p4=t4+1;
        char *nl=strchr(p4,'\n'); if(nl)*nl=0;
        int id=-1; for(int i=0;i<nchrom;i++) if(!strcmp(cnames[i],p0)){id=i;break;}
        if(id<0){ strcpy(cnames[nchrom],p0); id=nchrom++; }
        cid[nlines]=id; rlens[nlines]=strlen(p3); alens[nlines]=strlen(p4); nlines++;
    }
    free(line); fclose(f);
    fprintf(stderr,"loaded %lld lines\n",(long long)nlines);
}
typedef struct { uint32_t *counts; } Bits;
static void enc_extra(Bits *m, uint32_t bucket, uint64_t u, uint32_t state){
    if(bucket<2) return;
    uint64_t extra=u-(1ull<<(bucket-1)); uint32_t eb=bucket-1;
    for(uint32_t i=0;i<eb;i++){
        int bit=(int)((extra>>(eb-1-i))&1);
        uint64_t ctx=((uint64_t)min_u(bucket,31)*32+min_u(i,31));
        uint32_t p=model_prob(m->counts,ctx); enc_bit(p,bit); model_update(m->counts,ctx,bit);
    }
    (void)state;
}
static uint32_t rlb_buf[6000000], alb_buf[6000000];
static uint64_t ur[6000000], ua[6000000];
static void prep(){
    for(int64_t i=0;i<nlines;i++){
        ur[i]=zigzag(rlens[i]); ua[i]=zigzag(alens[i]);
        rlb_buf[i]=bit_length(ur[i]); alb_buf[i]=bit_length(ua[i]);
    }
}
static uint64_t ctx_ref_len(int id, int64_t i){
    uint32_t p1= i>0?rlb_buf[i-1]:0, p2=i>1?rlb_buf[i-2]:0, p3=i>2?rlb_buf[i-3]:0;
    uint32_t p1c=min_u(p1,15), p2c=min_u(p2,15), p3c=min_u(p3,7);
    uint32_t ch=(i>0 && cid[i]!=cid[i-1])?1:0;
    switch(id){
        case 0: return (uint64_t)min_u(p1,7)*8+min_u(p2,7); // v2
        case 1: return (uint64_t)p1c*16+p2c;
        case 2: return ((uint64_t)p1c*16+p2c)*8+p3c;
        case 3: return ((uint64_t)p1c*8+p3c)*2+ch;
        case 4: return 0;
        case 5: return hash32(((uint64_t)p1c*16+p2c)*16+min_u(p3,15)) & 4095;
    }
    return 0;
}
static uint64_t ctx_alt_len(int id, int64_t i){
    uint32_t p1= i>0?alb_buf[i-1]:0, p2=i>1?alb_buf[i-2]:0, p3=i>2?alb_buf[i-3]:0;
    uint32_t rl=rlb_buf[i];
    uint32_t p1c=min_u(p1,15), p2c=min_u(p2,15), p3c=min_u(p3,7);
    uint32_t ch=(i>0 && cid[i]!=cid[i-1])?1:0;
    uint32_t rlc = rl==2?0:(rl==3?1:(rl==4?2:(rl==5?3:(rl<=7?4:5)))); // rl bucket classes (note zigzag len bucket: len1->2, len2->3, len3->4, len4->5? len3 zigzag6 bl4; len4 zigzag8 bl4; wait compute classes)
    // actually rlb_buf: len1=2, len2=3, len3=4, len4=4, len5=5... len7=5? zigzag(7)=14 bl4? 14 bitlen=4; len8..15 ->5
    rlc = rl<=2?0:(rl==3?1:(rl==4?2:(rl==5?3:(rl==6?4:5))));
    switch(id){
        case 0: return (((uint64_t)min_u(p1,7)*8+min_u(p2,7))*2+ch)*2+(rl==2?1:0); // v2 (rl==1 => rlb==2)
        case 1: return ((((uint64_t)p1c*16+p2c)*2+ch)*2+(rl==2?1:0));
        case 2: return ((((uint64_t)p1c*16+p2c)*6+rlc)*2+ch);
        case 3: return ((((uint64_t)p1c*16+p2c)*2+ch)*2+(rl<=4?1:0)); // rl<=3?
        case 4: return ((((uint64_t)p1c*8+min_u(p2,7))*2+ch)*2+(rl==2?1:0));
        case 5: return 0;
        case 6: return hash32((((uint64_t)p1c*16+p2c)*16+min_u(p3,15))*2+ch) & 4095;
    }
    return 0;
}
static uint32_t nctx_ref(int id){ switch(id){case 0:return 64;case 1:return 256;case 2:return 2048;case 3:return 128;case 4:return 1;case 5:return 4096;} return 1; }
static uint32_t nctx_alt(int id){ switch(id){case 0:return 256;case 1:return 1024;case 2:return 3072;case 3:return 1024;case 4:return 512;case 5:return 1;case 6:return 4096;} return 1; }
static void run_ref(const char *name, int ids[], int nm, float lr, int mix){
    g_cost=0;
    uint32_t *counts[8]; for(int k=0;k<nm;k++) counts[k]=calloc((uint64_t)nctx_ref(ids[k])*64,4);
    Bits ex; ex.counts=calloc(1024,4);
    float w[6][8]; for(int i=0;i<6;i++) for(int k=0;k<nm;k++) w[i][k]=1.0f/nm;
    for(int64_t i=0;i<nlines;i++){
        uint32_t bucket=rlb_buf[i]; uint64_t u=ur[i];
        uint32_t ctxs[8]; for(int k=0;k<nm;k++) ctxs[k]=ctx_ref_len(ids[k],i);
        uint64_t mm=1;
        for(int bi=5;bi>=0;bi--){
            int bit=(bucket>>bi)&1;
            float st[8], sum=0;
            for(int k=0;k<nm;k++){
                uint32_t p=model_prob(counts[k], ((uint64_t)ctxs[k]<<6)+mm);
                float pf=(float)p/4096.0f; if(pf<1e-4f)pf=1e-4f; if(pf>1-1e-4f)pf=1-1e-4f;
                st[k]=logf(pf/(1.0f-pf)); sum += mix? w[bi][k]*st[k] : st[k]/nm;
            }
            float p1=squash(sum); if(p1<1)p1=1; if(p1>4095)p1=4095;
            uint32_t p0=(uint32_t)(p1+0.5f); if(p0<1)p0=1; if(p0>4095)p0=4095;
            enc_bit(p0,bit);
            if(mix&&lr>0){ float err=(float)(1-bit)-p1/4096.0f; for(int k=0;k<nm;k++) w[bi][k]+=lr*err*st[k]; }
            for(int k=0;k<nm;k++) model_update(counts[k], ((uint64_t)ctxs[k]<<6)+mm, bit);
            mm=(mm<<1)|(uint64_t)bit;
        }
        enc_extra(&ex,bucket,u,0);
    }
    printf("%-42s ref_len=%.0f B (gain=%.0f B)\n", name, (double)g_cost/256.0/8.0, (double)(490090.0-(double)g_cost/256.0/8.0));
    for(int k=0;k<nm;k++) free(counts[k]); free(ex.counts);
}
static void run_alt(const char *name, int ids[], int nm, float lr, int mix){
    g_cost=0;
    uint32_t *counts[8]; for(int k=0;k<nm;k++) counts[k]=calloc((uint64_t)nctx_alt(ids[k])*64,4);
    Bits ex; ex.counts=calloc(1024,4);
    float w[6][8]; for(int i=0;i<6;i++) for(int k=0;k<nm;k++) w[i][k]=1.0f/nm;
    for(int64_t i=0;i<nlines;i++){
        uint32_t bucket=alb_buf[i]; uint64_t u=ua[i];
        uint32_t ctxs[8]; for(int k=0;k<nm;k++) ctxs[k]=ctx_alt_len(ids[k],i);
        uint64_t mm=1;
        for(int bi=5;bi>=0;bi--){
            int bit=(bucket>>bi)&1;
            float st[8], sum=0;
            for(int k=0;k<nm;k++){
                uint32_t p=model_prob(counts[k], ((uint64_t)ctxs[k]<<6)+mm);
                float pf=(float)p/4096.0f; if(pf<1e-4f)pf=1e-4f; if(pf>1-1e-4f)pf=1-1e-4f;
                st[k]=logf(pf/(1.0f-pf)); sum += mix? w[bi][k]*st[k] : st[k]/nm;
            }
            float p1=squash(sum); if(p1<1)p1=1; if(p1>4095)p1=4095;
            uint32_t p0=(uint32_t)(p1+0.5f); if(p0<1)p0=1; if(p0>4095)p0=4095;
            enc_bit(p0,bit);
            if(mix&&lr>0){ float err=(float)(1-bit)-p1/4096.0f; for(int k=0;k<nm;k++) w[bi][k]+=lr*err*st[k]; }
            for(int k=0;k<nm;k++) model_update(counts[k], ((uint64_t)ctxs[k]<<6)+mm, bit);
            mm=(mm<<1)|(uint64_t)bit;
        }
        enc_extra(&ex,bucket,u,0);
    }
    printf("%-42s alt_len=%.0f B (gain=%.0f B)\n", name, (double)g_cost/256.0/8.0, (double)(423347.0-(double)g_cost/256.0/8.0));
    for(int k=0;k<nm;k++) free(counts[k]); free(ex.counts);
}
int main(int argc,char**argv){
    init_recip(); load(argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed"); prep();
    int r0[]={0}; run_ref("ref v2", r0,1,0,0);
    int r1[]={0,1,2,3,4}; run_ref("ref mix all5 lr0.001", r1,5,0.001f,1);
    int r2[]={0,1,2,3,5}; run_ref("ref mix 0,1,2,3,5 lr0.001", r2,5,0.001f,1);
    int a0[]={0}; run_alt("alt v2", a0,1,0,0);
    int a1[]={0,1,2,3,4,5}; run_alt("alt mix all6 lr0.001", a1,6,0.001f,1);
    int a2[]={0,1,2,3,4,5,6}; run_alt("alt mix all7 lr0.001", a2,7,0.001f,1);
    int a3[]={0,1,2,3,4,5,6}; run_alt("alt mix all7 lr0.0005", a3,7,0.0005f,1);
    return 0;
}
