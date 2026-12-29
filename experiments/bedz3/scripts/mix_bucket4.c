// Context-mixing experiment for GIAB start bucket (delta mode).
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
static uint32_t *bkt,*rlb,*alb,*typ,*plb,*ema4,*changed,*m4,*m8,*m16;
static void prep(){
    bkt=malloc(n*4); rlb=malloc(n*4); alb=malloc(n*4); typ=malloc(n*4); plb=malloc(n*4); ema4=malloc(n*4); changed=malloc(n*4); m4=malloc(n*4); m8=malloc(n*4); m16=malloc(n*4);
    int64_t ps=0; uint32_t pc=0xFFFFFFFF; uint32_t e=0;
    for(int64_t i=0;i<n;i++){
        uint32_t ch=(i==0||cid[i]!=pc)?1:0; changed[i]=ch;
        int64_t d=ch?starts[i]:starts[i]-ps;
        bkt[i]=bit_length(zigzag(d));
        rlb[i]=bit_length(zigzag(rlens[i]));
        alb[i]=bit_length(zigzag(alens[i]));
        typ[i]=(rlens[i]>1&&alens[i]==1)?0:((rlens[i]==1&&alens[i]>1)?1:((rlens[i]==1&&alens[i]==1)?2:3));
        plb[i]= i>0? rlb[i-1]:0;
        ema4[i]=min_u(e,15); e=(e*3+bkt[i])/4;
        uint32_t s4=0,s8=0,s16=0; int c4=0,c8=0,c16=0;
        for(int k=1;k<=16 && i>=k;k++){ s16+=bkt[i-k]; c16++; if(k<=8){s8+=bkt[i-k];c8++;} if(k<=4){s4+=bkt[i-k];c4++;} }
        m4[i]=c4?(s4+c4/2)/c4:0; m8[i]=c8?(s8+c8/2)/c8:0; m16[i]=c16?(s16+c16/2)/c16:0;
        ps=starts[i]; pc=cid[i];
    }
}
static inline uint32_t hash32(uint32_t x){ x ^= x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16; return x; }
static float squash(float x){ return 4096.0f/(1.0f+expf(-x)); }
typedef struct { uint32_t *counts; uint32_t nctx; } M;
static M mnew(uint32_t nctx){ M m; m.nctx=nctx; m.counts=calloc((uint64_t)nctx*64,4); return m; }
static uint32_t match_pred=0;
static uint16_t match_tab[1<<16];
static uint64_t ctx_for(int id, int64_t i){
    uint32_t p1=i>0?bkt[i-1]:0, p2=i>1?bkt[i-2]:0, p3=i>2?bkt[i-3]:0, p4=i>3?bkt[i-4]:0, p5=i>4?bkt[i-5]:0, p6=i>5?bkt[i-6]:0;
    uint32_t p1c=min_u(p1,31), p2c=min_u(p2,31), p3c=min_u(p3,31), p4c=min_u(p4,31), p5c=min_u(p5,31), p6c=min_u(p6,31);
    uint32_t em=min_u(ema4[i],15), p_lb=min_u(plb[i],7), currl=min_u(rlb[i],7), ch=changed[i];
    switch(id){
        case 0: return 0;
        case 1: return p1c;
        case 2: return p1c*32+p2c;
        case 3: return hash32((p1c*32+p2c)*32+p3c) & 4095;
        case 4: return hash32(((p1c*32+p2c)*32+p3c)*32+p4c) & 16383;
        case 5: return hash32((((p1c*32+p2c)*32+p3c)*32+p4c)*32+p5c) & 32767;
        case 6: return hash32((((((p1c*8+min_u(p2,7))*16+em)*8+p_lb)*8+currl)*2+ch)) & 16383;
        case 7: return hash32(((((((p1c*32+p2c)*8+min_u(p3,7))*16+em)*8+p_lb)*8+currl)*2+ch)) & 65535;
        case 8: return hash32((((((min_u(m4[i],31)*32+min_u(m8[i],31))*16+em)*8+p_lb)*8+currl)*2+ch)) & 16383;
        case 9: return hash32((((((p1c*32+p2c)*16+em)*8+p_lb)*8+currl)*2+ch)) & 32767;
        case 10: return p1c*16+em;
        case 11: return ((((min_u(p1,7)*16+em)*8+p_lb)*8+currl)*2+ch);
        case 12: return hash32(((((((p1c*32+p2c)*32+p3c)*32+p4c)*32+p5c)*32+p6c))) & 65535;
        case 13: return hash32(((p1c*32+p2c)*32+p3c)*32+p4c) & 65535;
        case 14: return hash32(((((p1c*32+p2c)*8+min_u(p3,7))*8+p_lb)*8+currl)*2+ch) & 32767;
        case 15: return hash32(((((min_u(m4[i],31)*32+min_u(m8[i],31))*16+em)*8+p_lb)*8+currl)*2+ch) & 32767;
        case 16: return match_pred & 31;
        case 17: return hash32(((((((p1c*32+p2c)*8+min_u(p3,7))*16+em)*8+p_lb)*8+currl)*2+ch)*8+min_u(alb[i],7)) & 65535;
        case 18: return ((((min_u(p1,7)*16+em)*8+p_lb)*8+currl)*2+ch)*8+min_u(alb[i],7);
        case 19: return ((((min_u(p1,7)*16+em)*8+p_lb)*8+currl)*2+ch)*4+typ[i];
        case 20: return hash32((((((((p1c*32+p2c)*8+min_u(p3,7))*16+em)*8+p_lb)*8+currl)*2+ch)*8+min_u(alb[i],7))*4+typ[i]) & 65535;
        case 21: return hash32((((((min_u(p1,7)*16+em)*8+p_lb)*8+currl)*2+ch)*8+min_u(alb[i],7))*4+typ[i]) & 32767;
        case 22: return (((min_u(p1,7)*16+em)*8+p_lb)*8+min_u(alb[i],7));
        case 23: return (((min_u(p1,7)*16+em)*8+p_lb)*4+typ[i]);
        case 24: return ((((min_u(p1,7)*16+em)*8+p_lb)*8+min_u(alb[i],7))*2+ch);
        case 25: return ((((min_u(p1,7)*16+em)*8+p_lb)*4+typ[i])*2+ch);
        case 26: return hash32((((((min_u(p1,7)*16+em)*8+p_lb)*8+currl)*2+ch)*4+typ[i])) & 32767;
        case 27: return hash32(((((p1c*32+p2c)*16+em)*8+p_lb)*8+min_u(alb[i],7))) & 32767;
        case 30: return hash32(((((((p1c*32+p2c)*8+min_u(p3,7))*16+em)*8+p_lb)*8+currl)*2+ch)) & 32767;
        case 31: return hash32((((((p1c*32+p2c)*32+p3c)*32+p4c)*32+p5c)*32+p6c)) & 32767;
        case 32: return hash32(((((p1c*32+p2c)*8+min_u(p3,7))*8+p_lb)*8+currl)*2+ch) & 16383;
        case 33: return hash32((((((min_u(m4[i],31)*32+min_u(m8[i],31))*16+em)*8+p_lb)*8+currl)*2+ch)) & 16383;
        case 34: return hash32(((p1c*32+p2c)*32+p3c)*32+p4c) & 8191;
        case 35: return hash32(((((((p1c*32+p2c)*8+min_u(p3,7))*16+em)*8+p_lb)*8+currl)*2+ch)) & 16383;
        case 36: return hash32((((((p1c*32+p2c)*32+p3c)*32+p4c)*32+p5c)*32+p6c)) & 16383;
        case 37: return hash32((((((min_u(m4[i],31)*32+min_u(m8[i],31))*16+em)*8+p_lb)*8+currl)*2+ch)) & 8191;
    }
    return 0;
}
static uint32_t nctx_for(int id){
    switch(id){
        case 0: return 1; case 1: return 32; case 2: return 1024;
        case 3: return 4096; case 4: return 16384; case 5: return 32768;
        case 6: return 16384; case 7: return 65536; case 8: return 16384;
        case 9: return 32768; case 10: return 512; case 11: return 16384;
        case 12: return 65536;
        case 13: return 65536;
        case 14: return 32768;
        case 15: return 32768;
        case 16: return 32;
        case 17: return 65536; case 18: return 131072; case 19: return 65536; case 20: return 65536; case 21: return 32768;
        case 22: return 8192; case 23: return 4096; case 24: return 16384; case 25: return 8192; case 26: return 32768; case 27: return 32768;
        case 30: return 32768; case 31: return 32768; case 32: return 16384; case 33: return 16384; case 34: return 8192; case 35: return 16384; case 36: return 16384; case 37: return 8192;
    }
    return 1;
}
static void run(const char *name, int ids[], int nm, float lr, int adaptive_w, int use_avg, int per_node){
    g_cost=0;
    M ms[24];
    for(int k=0;k<nm;k++) ms[k]=mnew(nctx_for(ids[k]));
    float w[64][24]; for(int i=0;i<64;i++) for(int k=0;k<nm;k++) w[i][k]=1.0f/nm;
    memset(match_tab,0,sizeof(match_tab));
    for(int64_t i=0;i<n;i++){
        uint32_t key=0;
        if(i>=3){
            key=hash32(((min_u(bkt[i-3],31)*32+min_u(bkt[i-2],31))*32+min_u(bkt[i-1],31))) & 65535;
            match_pred=match_tab[key];
        } else match_pred=0;
        uint64_t ctxs[24]; for(int k=0;k<nm;k++) ctxs[k]=ctx_for(ids[k],i);
        uint32_t sym=bkt[i];
        uint64_t mm=1;
        for(int bi=5;bi>=0;bi--){
            int bit=(sym>>bi)&1;
            float st[16]; float sum=0;
            int wi = per_node ? (int)(mm & 63) : bi;
            for(int k=0;k<nm;k++){
                uint32_t p=model_prob(ms[k].counts, (ctxs[k]<<6)+mm);
                float pf=(float)p/4096.0f; if(pf<1e-4f)pf=1e-4f; if(pf>1-1e-4f)pf=1-1e-4f;
                st[k]=logf(pf/(1.0f-pf));
                if(use_avg) sum += st[k];
                else sum += w[wi][k]*st[k];
            }
            float p1;
            if(use_avg) p1=squash(sum/nm); else p1=squash(sum);
            if(p1<1.0f)p1=1.0f; if(p1>4095.0f)p1=4095.0f;
            uint32_t p0=(uint32_t)(p1+0.5f);
            if(p0<1)p0=1; if(p0>4095)p0=4095;
            enc_bit(p0, bit);
            if(adaptive_w && !use_avg){
                float err=(float)(1-bit) - p1/4096.0f;
                for(int k=0;k<nm;k++) w[wi][k] += lr*err*st[k];
            }
            for(int k=0;k<nm;k++) model_update(ms[k].counts, (ctxs[k]<<6)+mm, bit);
            mm=(mm<<1)|(uint64_t)bit;
        }
        if(i>=3) match_tab[key]=(uint16_t)bkt[i];
    }
    printf("%-44s %.4f bits/line bucket=%.0f B gain_vs_v2=%.0f B\n", name, (double)g_cost/256.0/n, (double)g_cost/256.0/8.0, (double)(17947668.6-(double)g_cost/256.0)/8.0);
    for(int k=0;k<nm;k++) free(ms[k].counts);
}
int main(int argc,char**argv){
    init_recip(); load(argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed"); prep();
    int a0[]={11}; run("v2", a0,1,0,0,0,0);
    int a1[]={11,7,12,0,23}; run("5: 11,7,12,0,23", a1,5,0.003f,1,0,1);
    int a2[]={11,7,12,4,0,23}; run("6: 11,7,12,4,0,23", a2,6,0.003f,1,0,1);
    int a3[]={11,7,12,14,0,23}; run("6: 11,7,12,14,0,23", a3,6,0.003f,1,0,1);
    int a4[]={11,7,12,4,14,0,23}; run("7: 11,7,12,4,14,0,23", a4,7,0.003f,1,0,1);
    int a5[]={11,7,12,4,14,15,0,23}; run("8: 11,7,12,4,14,15,0,23", a5,8,0.003f,1,0,1);
    int a6[]={11,7,0,23}; run("4: 11,7,0,23", a6,4,0.003f,1,0,1);
    int a7[]={11,7,12,0,23}; run("5: lr.004", a7,5,0.004f,1,0,1);
    int a8[]={11,7,12,4,0,23}; run("6: lr.004", a8,6,0.004f,1,0,1);
    int a9[]={11,7,12,4,14,0,23}; run("7: lr.002", a9,7,0.002f,1,0,1);
    return 0;
}
