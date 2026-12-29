// Start-column model experiments v2: compact density contexts + adaptive cost.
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
static int64_t *delta; static uint64_t *uarr; static uint32_t *bkt,*rlb,*plb,*ema4,*changed,*mean2,*mean3,*mean4,*mean5,*mean6,*mean8,*mean16,*ema8,*ema16,*ema32;
static void prep(){
    delta=malloc(n*8); uarr=malloc(n*8); bkt=malloc(n*4); rlb=malloc(n*4); plb=malloc(n*4); ema4=malloc(n*4); changed=malloc(n*4);
    mean2=malloc(n*4); mean3=malloc(n*4); mean4=malloc(n*4); mean5=malloc(n*4); mean6=malloc(n*4); mean8=malloc(n*4); mean16=malloc(n*4);
    ema8=malloc(n*4); ema16=malloc(n*4); ema32=malloc(n*4);
    int64_t ps=0,pe=0; uint32_t pc=0xFFFFFFFF; uint32_t e4=0,e8=0,e16=0,e32=0;
    for(int64_t i=0;i<n;i++){
        uint32_t ch=(i==0||cid[i]!=pc)?1:0; changed[i]=ch;
        delta[i]=ch?starts[i]:starts[i]-ps;
        uarr[i]=zigzag(delta[i]); bkt[i]=bit_length(uarr[i]);
        rlb[i]=bit_length(zigzag(rlens[i]));
        plb[i]= i>0 ? rlb[i-1] : 0;
        ema4[i]=min_u(e4,15);
        ema8[i]=min_u(e8/8,31); ema16[i]=min_u(e16/8,31); ema32[i]=min_u(e32/8,31);
        uint32_t b=bkt[i];
        e4=(e4*3+b)/4;
        e8 = e8 + ((int32_t)b*256 - (int32_t)e8)/8;
        e16 = e16 + ((int32_t)b*256 - (int32_t)e16)/16;
        e32 = e32 + ((int32_t)b*256 - (int32_t)e32)/32;
        uint32_t s2=0,s3=0,s4=0,s5=0,s6=0,s8=0,s16=0; int c2=0,c3=0,c4=0,c5=0,c6=0,c8=0,c16=0;
        for(int k=1;k<=16 && i>=k;k++){ uint32_t pb=bkt[i-k]; s16+=pb;c16++; if(k<=8){s8+=pb;c8++;} if(k<=6){s6+=pb;c6++;} if(k<=5){s5+=pb;c5++;} if(k<=4){s4+=pb;c4++;} if(k<=3){s3+=pb;c3++;} if(k<=2){s2+=pb;c2++;} }
        mean2[i]=(s2+c2/2)/c2; mean3[i]=(s3+c3/2)/c3; mean4[i]=(s4+c4/2)/c4; mean5[i]=(s5+c5/2)/c5;
        mean6[i]=(s6+c6/2)/c6; mean8[i]=(s8+c8/2)/c8; mean16[i]=(s16+c16/2)/c16;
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
static inline uint32_t mix_prob(uint32_t pA, uint32_t cA, uint32_t pB, uint32_t cB, uint32_t K){
    uint32_t nB=(cB&0xFFFF)+(cB>>16);
    uint64_t num=(uint64_t)nB*pB+(uint64_t)K*pA;
    uint32_t p=(uint32_t)(num/(nB+K)); if(p<1)p=1; else if(p>4095)p=4095; return p;
}
static inline void mixed_tree_enc(Tree *A, Tree *B, uint64_t ctxA, uint64_t ctxB, uint32_t sym, uint32_t K){
    uint64_t baseA=ctxA<<A->nbits, baseB=ctxB<<B->nbits, mm=1;
    for(int i=(int)A->nbits-1;i>=0;i--){
        int bit=(sym>>i)&1; uint64_t iA=baseA+mm, iB=baseB+mm;
        uint32_t pA=model_prob(A->counts,iA), pB=model_prob(B->counts,iB);
        uint32_t p=mix_prob(pA,A->counts[iA],pB,B->counts[iB],K);
        enc_bit(p,bit); model_update(A->counts,iA,bit); model_update(B->counts,iB,bit);
        mm=(mm<<1)|(uint64_t)bit;
    }
}
typedef struct { uint32_t *counts; } Bits;
static Bits bnew(uint64_t nctx){ Bits b; b.counts=calloc(nctx,4); return b; }
static inline void bit_enc(Bits *m,uint64_t ctx,int bit){
    uint32_t p=model_prob(m->counts,ctx); enc_bit(p,bit); model_update(m->counts,ctx,bit);
}
static inline void mixed_bit_enc(Bits *A, Bits *B, uint64_t ctxA, uint64_t ctxB, int bit, uint32_t K){
    uint32_t pA=model_prob(A->counts,ctxA), pB=model_prob(B->counts,ctxB);
    uint32_t p=mix_prob(pA,A->counts[ctxA],pB,B->counts[ctxB],K);
    enc_bit(p,bit); model_update(A->counts,ctxA,bit); model_update(B->counts,ctxB,bit);
}
// context ids
static uint64_t ctx_fn(int id, uint32_t i, int *size){
    uint32_t pb=min_u(bkt[i-1<i?i:i],31); // unused
    uint32_t p1 = i>0?min_u(bkt[i-1],31):0;
    uint32_t p2 = i>1?min_u(bkt[i-2],31):0;
    uint32_t em=min_u(ema4[i],15), p_lb=min_u(plb[i],7), currl=min_u(rlb[i],7), ch=changed[i];
    uint32_t m2=min_u(mean2[i],31), m3=min_u(mean3[i],31), m4=min_u(mean4[i],31), m5=min_u(mean5[i],31), m6=min_u(mean6[i],31), m8=min_u(mean8[i],31);
    uint32_t e8=min_u(ema8[i],31), e16=min_u(ema16[i],31), e32=min_u(ema32[i],31);
    switch(id){
        case 0: *size=16384; return ((((uint64_t)min_u(p1,7)*16+em)*8+p_lb)*8+currl)*2+ch; // v2
        case 1: *size=32*32; return (uint64_t)m4*32+p1;
        case 2: *size=32*32*8*8*2; return ((((uint64_t)m4*32+p1)*8+p_lb)*8+currl)*2+ch;
        case 3: *size=32*16*32; return ((uint64_t)m4*16+em)*32+p1;
        case 4: *size=16*32*8*8*2; return ((((uint64_t)min_u(m4,15)*32+p1)*8+p_lb)*8+currl)*2+ch;
        case 5: *size=32*32*8; return ((uint64_t)m4*32+p1)*8+min_u(p_lb,7);
        case 6: *size=32*32*2; return ((uint64_t)m4*32+p1)*2+ch;
        case 7: *size=32*32*32; return ((uint64_t)m4*32+p1)*32+p2;
        case 8: *size=32*16*32; return ((uint64_t)m4*16+min_u(e8,15))*32+p1;
        case 9: *size=32*32*8*8*2; return ((((uint64_t)m4*32+p1)*8+p_lb)*8+currl)*2+ch;
        case 10: *size=32*32*16; return ((uint64_t)m4*32+p1)*16+min_u(ema8[i],15);
        case 11: *size=32*32; return (uint64_t)m3*32+p1;
        case 12: *size=32*32; return (uint64_t)m2*32+p1;
        case 13: *size=32*32; return (uint64_t)m5*32+p1;
        case 14: *size=32*32; return (uint64_t)m6*32+p1;
        case 15: *size=32*32; return (uint64_t)e8*32+p1;
        case 16: *size=32*32; return (uint64_t)e16*32+p1;
        case 17: *size=32*32; return (uint64_t)e32*32+p1;
        case 18: *size=32*32*8*2; return (((uint64_t)m4*32+p1)*8+p_lb)*2+ch;
        case 19: *size=32*32*8*8; return (((uint64_t)m4*32+p1)*8+p_lb)*8+currl;
        case 20: *size=8*8*16*8*8*2; return (((((uint64_t)min_u(p1,7)*8+min_u(p2,7))*16+em)*8+p_lb)*8+currl)*2+ch;
        case 21: *size=32*32*32; return ((uint64_t)m4*32+p1)*32+min_u(p2,31);
        case 22: *size=32*32*8*8*2; return ((((uint64_t)m8*32+p1)*8+p_lb)*8+currl)*2+ch;
        case 23: *size=32*32*8*8*2; return ((((uint64_t)m3*32+p1)*8+p_lb)*8+currl)*2+ch;
        case 24: *size=32*32*8*8*2; return ((((uint64_t)m5*32+p1)*8+p_lb)*8+currl)*2+ch;
    }
    *size=1; return 0;
}
static void enc_extra(Bits *m, uint32_t bucket, uint64_t u, int mode, uint32_t st){
    if(bucket<2) return;
    uint64_t extra=u-(1ull<<(bucket-1)); uint32_t eb=bucket-1; uint64_t pref=0;
    for(uint32_t i=0;i<eb;i++){
        int bit=(int)((extra>>(eb-1-i))&1);
        uint32_t bk=min_u(bucket,31), ii=min_u(i,31);
        uint64_t ctx;
        if(mode==2) ctx=((uint64_t)bk*32+ii)*8+st; // v2
        else if(mode==20) ctx=((uint64_t)bk*32+ii)*8+min_u(st,7); // v2 with mean4 state
        else if(mode==21) ctx=((uint64_t)bk*32+ii)*16+min_u(st,15);
        else if(mode==22){ uint64_t pc = i<=1?pref:(pref&3); ctx=(((uint64_t)bk*32+ii)*4+pc)*8+min_u(st,7); }
        else if(mode==23) ctx=((uint64_t)bk*32+ii)*32+min_u(st,31);
        else ctx=((uint64_t)bk*32+ii)*8+min_u(st,7);
        bit_enc(m, ctx, bit);
        pref=(pref<<1)|(uint64_t)bit;
    }
}
typedef struct { const char *name; int cidA, cidB, mixK; int exmode; int exstate; } Cfg;
static void run(Cfg *c){
    g_cost=0;
    int szA, szB; ctx_fn(c->cidA,0,&szA);
    Tree A=tnew(szA,6);
    Tree B=tnew(c->cidB>=0?({int z; ctx_fn(c->cidB,0,&z); z;}):1,6);
    Bits ex=bnew(1<<21);
    uint64_t bkt_cost=0, ex_cost=0;
    for(int64_t i=0;i<n;i++){
        uint64_t c0=g_cost;
        int sz;
        uint64_t cA=ctx_fn(c->cidA,i,&sz);
        if(c->cidB<0) tree_enc(&A,cA,bkt[i]);
        else { int sz2; uint64_t cB=ctx_fn(c->cidB,i,&sz2); mixed_tree_enc(&A,&B,cA,cB,bkt[i],c->mixK); }
        uint64_t c1=g_cost;
        uint32_t st=0;
        if(c->exstate==0) st=min_u(plb[i],7);
        else if(c->exstate==1) st=min_u(mean4[i],15);
        else if(c->exstate==2) st=min_u(ema4[i],15);
        else if(c->exstate==3) st=min_u(mean4[i],31);
        else if(c->exstate==4) st=min_u(mean8[i],15);
        else if(c->exstate==5) st=min_u(plb[i],7); // v2
        enc_extra(&ex,bkt[i],uarr[i],c->exmode,st);
        bkt_cost+=c1-c0; ex_cost+=g_cost-c1;
    }
    printf("%-46s %.4f bits/line = %.0f B (bucket=%.0f B extra=%.0f B) gain=%.0f B\n",
        c->name,(double)g_cost/256.0/n,(double)g_cost/256.0/8.0,(double)bkt_cost/256.0/8.0,(double)ex_cost/256.0/8.0,
        (double)(85739139.2-23188.3-18240682.1-12762179.0-(double)g_cost/256.0)/8.0);
    free(A.counts); free(B.counts); free(ex.counts);
}
int main(int argc, char **argv){
    init_recip();
    const char *path=argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed";
    load(path); prep();
    Cfg cfgs[] = {
        {"v2 baseline",0,-1,0,2,5},
        {"mean4,p1",1,-1,0,2,5},
        {"mean4,p1,plb,rlb,ch",2,-1,0,2,5},
        {"mean4,ema4,p1",3,-1,0,2,5},
        {"mean4(16),p1,plb,rlb,ch",4,-1,0,2,5},
        {"mean4,p1,plb",5,-1,0,2,5},
        {"mean4,p1,ch",6,-1,0,2,5},
        {"mean4,p1,p2",7,-1,0,2,5},
        {"mean4,ema8(16),p1",8,-1,0,2,5},
        {"mean4,p1,ema8(16)",10,-1,0,2,5},
        {"mean3,p1",11,-1,0,2,5},
        {"mean2,p1",12,-1,0,2,5},
        {"mean5,p1",13,-1,0,2,5},
        {"mean6,p1",14,-1,0,2,5},
        {"ema8,p1",15,-1,0,2,5},
        {"ema16,p1",16,-1,0,2,5},
        {"ema32,p1",17,-1,0,2,5},
        {"mean4,p1,plb,ch",18,-1,0,2,5},
        {"mean4,p1,plb,rlb",19,-1,0,2,5},
        {"v2(7,7,ema,plb,rlb,ch)",20,-1,0,2,5},
        {"mean4,p1,p2b",21,-1,0,2,5},
        {"mean8,p1,plb,rlb,ch",22,-1,0,2,5},
        {"mean3,p1,plb,rlb,ch",23,-1,0,2,5},
        {"mean5,p1,plb,rlb,ch",24,-1,0,2,5},
        {"mix v2 + mean4,p1,plb,rlb,ch K32",0,2,32,2,5},
        {"mix mean4,p1 + v2 K32",1,0,32,2,5},
        {"mix mean4,p1,plb,rlb,ch + v2 K32",2,0,32,2,5},
        {"mix mean4,p1 + mean4,ema4,p1 K16",1,3,16,2,5},
        {"v2 bkt + ex v2(plb)",0,-1,0,2,5},
        {"v2 bkt + ex mode20 mean4 st",0,-1,0,20,1},
        {"v2 bkt + ex mode21 mean4(16)",0,-1,0,21,1},
        {"v2 bkt + ex mode22 prefix2 mean4",0,-1,0,22,1},
        {"v2 bkt + ex mode23 mean4(32)",0,-1,0,23,3},
        {"v2 bkt + ex mode21 ema4(16)",0,-1,0,21,2},
        {"v2 bkt + ex mode21 mean8(16)",0,-1,0,21,4},
    };
    int ncfg=sizeof(cfgs)/sizeof(cfgs[0]);
    for(int k=0;k<ncfg;k++) run(&cfgs[k]);
    return 0;
}
