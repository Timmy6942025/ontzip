#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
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
static int64_t *delta; static uint64_t *uarr; static uint32_t *bkt,*rlb,*alb,*plb,*palb,*changed;
static uint32_t *ema[8]; // different W: 2,3,4,6,8,12,16,32
static int emaW[8]={2,3,4,6,8,12,16,32};
static void prep(){
    delta=malloc(n*8); uarr=malloc(n*8); bkt=malloc(n*4); rlb=malloc(n*4); alb=malloc(n*4); plb=malloc(n*4); palb=malloc(n*4); changed=malloc(n*4);
    for(int j=0;j<8;j++) ema[j]=malloc(n*4);
    int64_t ps=0,pe=0; uint32_t pc=0xFFFFFFFF; uint32_t e[8]={0};
    for(int64_t i=0;i<n;i++){
        uint32_t ch=(i==0||cid[i]!=pc)?1:0; changed[i]=ch;
        delta[i]=ch?starts[i]:starts[i]-ps;
        uarr[i]=zigzag(delta[i]); bkt[i]=bit_length(uarr[i]);
        rlb[i]=bit_length(zigzag(rlens[i])); alb[i]=bit_length(zigzag(alens[i]));
        plb[i]= i>0 ? rlb[i-1] : 0;
        palb[i]= i>0 ? alb[i-1] : 0;
        for(int j=0;j<8;j++){ ema[j][i]=e[j]; e[j]=(e[j]*(emaW[j]-1)+bkt[i])/emaW[j]; }
        ps=starts[i]; pe=ends[i]; pc=cid[i];
    }
}
typedef struct { uint32_t nbits; uint32_t *counts; } Tree;
static Tree tnew(uint64_t nctx,uint32_t nbits){ Tree t; t.nbits=nbits; t.counts=calloc(nctx*(1ull<<nbits),4); return t; }
static inline void tree_enc(Tree *t, uint64_t ctx, uint32_t sym){
    uint64_t base=ctx<<t->nbits, mm=1;
    for(int i=(int)t->nbits-1;i>=0;i--){
        int bit=(sym>>i)&1; uint64_t idx=base+mm;
        uint32_t p=model_prob(t->counts,idx); enc_bit(p,bit); model_update(t->counts,idx,bit);
        mm=(mm<<1)|(uint64_t)bit;
    }
}
typedef struct { const char *name; int pbc,p2c,emaj,emal,plbc,rlbc,chb,albc,chromb,palb; } P;
static void run(P *p){
    g_cost=0;
    uint32_t *ec=ema[p->emaj];
    int p1n=p->pbc+1, p2n=p->p2c+1, emn=p->emal+1, plbn=p->plbc+1, rlbn=p->rlbc+1, chn=p->chb?2:1, albn=p->albc+1, chrn=p->chromb?32:1, palbn=p->palb+1;
    uint64_t sz=(uint64_t)p1n*p2n*emn*plbn*rlbn*chn*albn*chrn*palbn;
    Tree T=tnew(sz,6);
    for(int64_t i=0;i<n;i++){
        uint32_t p1=min_u(bkt[i>0?i-1:0],p->pbc);
        uint32_t p2=min_u(bkt[i>1?i-2:0],p->p2c);
        uint32_t em=min_u(ec[i],p->emal);
        uint32_t p_lb=min_u(plb[i],p->plbc), currl=min_u(rlb[i],p->rlbc);
        uint32_t ch=p->chb?changed[i]:0;
        uint32_t al=min_u(alb[i],p->albc);
        uint32_t cr=p->chromb?cid[i]:0;
        uint32_t pa=min_u(palb[i],p->palb);
        uint64_t ctx=((((((((uint64_t)p1*p2n+p2)*emn+em)*plbn+p_lb)*rlbn+currl)*chn+ch)*albn+al)*chrn+cr)*palbn+pa;
        tree_enc(&T,ctx,bkt[i]);
    }
    printf("%-40s %.4f bits/line bucket=%.0f B gain=%.0f B\n",p->name,(double)g_cost/256.0/n,(double)g_cost/256.0/8.0,(double)(17947668.6-(double)g_cost/256.0)/8.0);
    free(T.counts);
}
int main(int argc,char**argv){
    init_recip(); load(argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed"); prep();
    P ps[] = {
        {"v2: pb7 ema4(16) plb7 rlb7 ch",7,0,2,15,7,7,1,0,0,0},
        {"pb7 ema4(16) plb7 rlb7 ch al7",7,0,2,15,7,7,1,7,0,0},
        {"pb7 ema4(16) plb7 rlb7 ch palb7",7,0,2,15,7,7,1,0,0,7},
        {"pb7 ema4(16) plb7 rlb7 ch chrom",7,0,2,15,7,7,1,0,1,0},
        {"pb7 ema2(16) plb7 rlb7 ch",7,0,0,15,7,7,1,0,0,0},
        {"pb7 ema3(16) plb7 rlb7 ch",7,0,1,15,7,7,1,0,0,0},
        {"pb7 ema6(16) plb7 rlb7 ch",7,0,3,15,7,7,1,0,0,0},
        {"pb7 ema8(16) plb7 rlb7 ch",7,0,4,15,7,7,1,0,0,0},
        {"pb7 ema4(8) plb7 rlb7 ch",7,0,2,7,7,7,1,0,0,0},
        {"pb7 ema4(31) plb7 rlb7 ch",7,0,2,31,7,7,1,0,0,0},
        {"pb15 ema4(16) plb7 rlb7 ch",15,0,2,15,7,7,1,0,0,0},
        {"pb31 ema4(16) plb7 rlb7 ch",31,0,2,15,7,7,1,0,0,0},
        {"pb11 ema4(16) plb7 rlb7 ch",11,0,2,15,7,7,1,0,0,0},
        {"pb7 p2(7) ema4(16) plb7 rlb7 ch",7,7,2,15,7,7,1,0,0,0},
        {"pb7 p2(15) ema4(16) plb7 rlb7 ch",7,15,2,15,7,7,1,0,0,0},
        {"pb7 ema4(16) plb15 rlb15 ch",7,0,2,15,15,15,1,0,0,0},
        {"pb7 ema4(16) plb3 rlb7 ch",7,0,2,15,3,7,1,0,0,0},
        {"pb7 ema4(16) plb7 rlb3 ch",7,0,2,15,7,3,1,0,0,0},
        {"pb7 ema4(16) plb7 rlb7 (no ch)",7,0,2,15,7,7,0,0,0,0},
        {"pb7 ema4(16) plb7 rlb7 ch al15",7,0,2,15,7,7,1,15,0,0},
        {"pb7 ema6(16) plb7 rlb7 ch al15",7,0,3,15,7,7,1,15,0,0},
    };
    int np=sizeof(ps)/sizeof(ps[0]);
    for(int i=0;i<np;i++) run(&ps[i]);
    return 0;
}
