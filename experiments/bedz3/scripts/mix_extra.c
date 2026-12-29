// Extra-bit context mixing experiments for GIAB start column (delta mode).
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
static int64_t *starts,*ends; static int32_t *rlens,*alens; static uint32_t *cid; static int64_t n; static int nchrom=0; static char cnames[64][64];
static int chrom_id(const char*s){ for(int i=0;i<nchrom;i++) if(!strcmp(cnames[i],s)) return i; strcpy(cnames[nchrom],s); return nchrom++; }
static void load(const char *path){
    FILE *f=fopen(path,"r"); if(!f){perror("open");exit(1);} 
    size_t cap=6000000;
    starts=malloc(cap*8); ends=malloc(cap*8); rlens=malloc(cap*4); alens=malloc(cap*4); cid=malloc(cap*4);
    char *line=malloc(1<<20); n=0;
    while(fgets(line,1<<20,f)){
        char *p0=line; char *t1=strchr(p0,'\t'); if(!t1) continue; *t1=0; char *p1=t1+1;
        char *t2=strchr(p1,'\t'); *t2=0; char *p2=t2+1;
        char *t3=strchr(p2,'\t'); if(!t3){continue;} *t3=0; char *p3=t3+1;
        char *t4=strchr(p3,'\t'); if(!t4) continue; *t4=0; char *p4=t4+1;
        char *nl=strchr(p4,'\n'); if(nl)*nl=0;
        starts[n]=atoll(p1); ends[n]=atoll(p2); cid[n]=chrom_id(p0); rlens[n]=strlen(p3); alens[n]=strlen(p4); n++;
    }
    free(line); fclose(f);
    fprintf(stderr,"loaded %lld lines %d chroms\n",(long long)n,nchrom);
}
static uint32_t *bkt,*u32,*rlb,*plb,*ema4,*changed,*m4,*m8;
static uint64_t *uarr;
static void prep(){
    bkt=malloc(n*4); rlb=malloc(n*4); plb=malloc(n*4); ema4=malloc(n*4); changed=malloc(n*4); m4=malloc(n*4); m8=malloc(n*4); uarr=malloc(n*8);
    int64_t ps=0; uint32_t pc=0xFFFFFFFF; uint32_t e=0;
    for(int64_t i=0;i<n;i++){
        uint32_t ch=(i==0||cid[i]!=pc)?1:0; changed[i]=ch;
        int64_t d=ch?starts[i]:starts[i]-ps;
        uarr[i]=zigzag(d); bkt[i]=bit_length(uarr[i]);
        rlb[i]=bit_length(zigzag(rlens[i]));
        plb[i]= i>0? rlb[i-1]:0;
        ema4[i]=min_u(e,15); e=(e*3+bkt[i])/4;
        uint32_t s4=0,s8=0; int c4=0,c8=0;
        for(int k=1;k<=8 && i>=k;k++){ s8+=bkt[i-k]; c8++; if(k<=4){s4+=bkt[i-k];c4++;} }
        m4[i]=c4?(s4+c4/2)/c4:0; m8[i]=c8?(s8+c8/2)/c8:0;
        ps=starts[i]; pc=cid[i];
    }
    (void)u32;
}
static uint32_t nctx_for(int id){
    switch(id){
        case 0: return 32*32*8; // v2: bucket,i,plb7
        case 1: return 32*32*16; // bucket,i,ema16
        case 2: return 32*32*32; // bucket,i,mean4
        case 3: return 32*32*4; // bucket,i,prefix2
        case 4: return 32*32*16; // bucket,i,prefix4
        case 5: return 32*32*8; // bucket,i,pb7
        case 6: return 32*32; // bucket,i
        case 7: return 32*32*16; // bucket,i,mean8
        case 8: return 32*32*8*8; // bucket,i,plb7,ema8
        case 9: return 32*32*4*8; // bucket,i,prefix2,plb7
        case 10: return 32*32*16*8; // bucket,i,prefix4,plb7
    }
    return 1;
}
static inline uint64_t ctx_for(int id, uint32_t i, uint32_t bucket, uint32_t bitidx, uint32_t pref, uint32_t plb, uint32_t ema, uint32_t mean4, uint32_t mean8, uint32_t pb){
    uint32_t bk=min_u(bucket,31), ii=min_u(bitidx,31);
    switch(id){
        case 0: return (bk*32+ii)*8+min_u(plb,7);
        case 1: return (bk*32+ii)*16+min_u(ema,15);
        case 2: return (bk*32+ii)*32+min_u(mean4,31);
        case 3: return (bk*32+ii)*4+min_u(pref,3);
        case 4: return (bk*32+ii)*16+min_u(pref,15);
        case 5: return (bk*32+ii)*8+min_u(pb,7);
        case 6: return (bk*32+ii);
        case 7: return (bk*32+ii)*16+min_u(mean8,15);
        case 8: return ((bk*32+ii)*8+min_u(plb,7))*8+min_u(ema,7);
        case 9: return ((bk*32+ii)*4+min_u(pref,3))*8+min_u(plb,7);
        case 10: return ((bk*32+ii)*16+min_u(pref,15))*8+min_u(plb,7);
    }
    return 0;
}
static float squash(float x){ return 4096.0f/(1.0f+expf(-x)); }
static void run(const char *name, int ids[], int nm, float lr, int mix){
    g_cost=0;
    uint32_t *counts[12];
    for(int k=0;k<nm;k++) counts[k]=calloc(nctx_for(ids[k]),4);
    float w[32][12]; for(int i=0;i<32;i++) for(int k=0;k<nm;k++) w[i][k]=1.0f/nm;
    uint32_t prev_bucket=0;
    for(int64_t li=0;li<n;li++){
        uint32_t bucket=bkt[li]; uint64_t u=uarr[li];
        uint32_t plbv=min_u(plb[li],7), ema=ema4[li], mean4=m4[li], mean8=m8[li], pb=prev_bucket;
        if(bucket>=2){
            uint64_t extra=u-(1ull<<(bucket-1)); uint32_t eb=bucket-1; uint64_t pref=0;
            for(uint32_t i=0;i<eb;i++){
                int bit=(int)((extra>>(eb-1-i))&1);
                uint32_t prefv=(uint32_t)pref;
                float st[12], sum=0;
                for(int k=0;k<nm;k++){
                    uint64_t ctx=ctx_for(ids[k],0,bucket,i,prefv,plbv,ema,mean4,mean8,pb);
                    uint32_t pr=model_prob(counts[k],ctx);
                    float pf=(float)pr/4096.0f; if(pf<1e-4f)pf=1e-4f; if(pf>1-1e-4f)pf=1-1e-4f;
                    st[k]=logf(pf/(1.0f-pf));
                    sum += mix? w[min_u(i,31)][k]*st[k] : st[k]/nm;
                }
                float p1=squash(sum);
                if(p1<1)p1=1; if(p1>4095)p1=4095;
                uint32_t p0=(uint32_t)(p1+0.5f); if(p0<1)p0=1; if(p0>4095)p0=4095;
                enc_bit(p0,bit);
                if(mix && lr>0){ float err=(float)(1-bit)-p1/4096.0f; for(int k=0;k<nm;k++) w[min_u(i,31)][k]+=lr*err*st[k]; }
                for(int k=0;k<nm;k++){
                    uint64_t ctx=ctx_for(ids[k],0,bucket,i,prefv,plbv,ema,mean4,mean8,pb);
                    model_update(counts[k],ctx,bit);
                }
                pref=(pref<<1)|(uint64_t)bit;
            }
        }
        prev_bucket=bucket;
    }
    printf("%-46s extra=%.0f B (gain=%.0f B)\n", name, (double)g_cost/256.0/8.0, (double)(4595677.0-(double)g_cost/256.0/8.0));
    for(int k=0;k<nm;k++) free(counts[k]);
}
int main(int argc,char**argv){
    init_recip(); load(argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed"); prep();
    int a0[]={0}; run("v2 extra (bucket,i,plb7)", a0,1,0,0);
    int a1[]={0,1}; run("mix v2+ema16 avg", a1,2,0,0);
    int a2[]={0,1}; run("mix v2+ema16 lr0.001", a2,2,0.001f,1);
    int a3[]={0,1,2,4,5}; run("mix v2+ema+m4+pref4+pb lr0.001", a3,5,0.001f,1);
    int a4[]={0,1,2,3,4,5,6,7}; run("mix 8 models lr0.001", a4,8,0.001f,1);
    int a5[]={0,1,2,3,4,5,6,7,8,9,10}; run("mix 11 models lr0.001", a5,11,0.001f,1);
    int a6[]={0,1,2,3,4,5,6,7}; run("mix 8 models lr0.0005", a6,8,0.0005f,1);
    int a7[]={0,1,2,3,4,5,6,7}; run("mix 8 models lr0.002", a7,8,0.002f,1);
    return 0;
}
