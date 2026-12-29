// Start-column model experiments on GIAB BED (exact adaptive cost).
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

static int64_t *delta, *gap;
static uint32_t *dbkt,*gbkt,*rlb,*alb,*pb1,*pb2,*pb3,*ema4,*plb,*chrom_arr,*changed,*mean4,*mean8,*mean2,*mean16,*d4;
static uint64_t *u_delta,*u_gap;

static void prep(int mode){
    delta=malloc(n*8); gap=malloc(n*8); u_delta=malloc(n*8); u_gap=malloc(n*8);
    dbkt=malloc(n*4); gbkt=malloc(n*4); rlb=malloc(n*4); alb=malloc(n*4);
    pb1=malloc(n*4); pb2=malloc(n*4); pb3=malloc(n*4); ema4=malloc(n*4); plb=malloc(n*4); d4=malloc(n*4); chrom_arr=malloc(n*4); changed=malloc(n*4);
    mean2=malloc(n*4); mean4=malloc(n*4); mean8=malloc(n*4); mean16=malloc(n*4);
    int64_t ps=0,pe=0; uint32_t pc=0xFFFFFFFF; uint32_t e=0;
    uint32_t hist[32]; memset(hist,0,sizeof(hist)); int hn=0;
    for(int64_t i=0;i<n;i++){
        uint32_t ch=(i==0||cid[i]!=pc)?1:0; changed[i]=ch;
        delta[i]=ch?starts[i]:starts[i]-ps;
        gap[i]=ch?starts[i]:starts[i]-pe;
        u_delta[i]=zigzag(delta[i]); u_gap[i]=zigzag(gap[i]);
        dbkt[i]=bit_length(u_delta[i]); gbkt[i]=bit_length(u_gap[i]);
        rlb[i]=bit_length(zigzag(rlens[i])); alb[i]=bit_length(zigzag(alens[i]));
        pb1[i]= i>0 ? (mode==0?dbkt[i-1]:gbkt[i-1]) : 0;
        pb2[i]= i>1 ? (mode==0?dbkt[i-2]:gbkt[i-2]) : 0;
        pb3[i]= i>2 ? (mode==0?dbkt[i-3]:gbkt[i-3]) : 0;
        ema4[i]=min_u(e,15);
        uint32_t b=(mode==0?dbkt[i]:gbkt[i]);
        e=(e*3+b)/4;
        plb[i]= i>0 ? rlb[i-1] : 0;
        // rolling sums of last k buckets (causal)
        uint32_t s2=0,s4=0,s8=0,s16=0; int c2=0,c4=0,c8=0,c16=0;
        for(int k=1;k<=16 && i>=k;k++){ uint32_t pb=(mode==0?dbkt[i-k]:gbkt[i-k]); s16+=pb; c16++; if(k<=8){s8+=pb;c8++;} if(k<=4){s4+=pb;c4++;} if(k<=2){s2+=pb;c2++;} }
        mean2[i]= c2? (s2+c2/2)/c2 : 0;
        mean4[i]= c4? (s4+c4/2)/c4 : 0;
        mean8[i]= c8? (s8+c8/2)/c8 : 0;
        mean16[i]= c16? (s16+c16/2)/c16 : 0;
        int64_t s=0; for(int k=1;k<=4;k++) if(i>=k){ int64_t g=gap[i-k]; if(g<0)g=-g; if(g>100000)g=100000; s+=g; }
        uint32_t du=bit_length(zigzag(s)); d4[i]=du>31?31:du;
        chrom_arr[i]=cid[i];
        ps=starts[i]; pe=ends[i]; pc=cid[i];
    }
    (void)hist;(void)hn;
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

// extra encoder: mode selects context formula; returns bits
// mode 2 = v2; mode 10 = bucket,i,prefix(4),state(ema/mean4?) etc
static void enc_extra(Bits *m, uint32_t bucket, uint64_t u, int mode, uint64_t st, uint64_t st2){
    if(bucket<2) return;
    uint64_t extra=u-(1ull<<(bucket-1)); uint32_t eb=bucket-1; uint64_t pref=0;
    for(uint32_t i=0;i<eb;i++){
        int bit=(int)((extra>>(eb-1-i))&1);
        uint64_t ctx=0;
        uint32_t bk=min_u(bucket,31), ii=min_u(i,31);
        if(mode==2) ctx=((uint64_t)bk*32+ii)*8+st;
        else if(mode==10){ uint64_t pc = i<=3?pref:(pref&15); ctx=(((uint64_t)bk*32+ii)*16+pc)*16+st; }
        else if(mode==11){ uint64_t pc = i<=2?pref:(pref&7); ctx=(((uint64_t)bk*32+ii)*8+pc)*16+st; }
        else if(mode==12){ uint64_t pc = i<=2?pref:(pref&7); ctx=((((uint64_t)bk*32+ii)*8+pc)*32+st)*8+st2; }
        else if(mode==13){ uint64_t pc = i<=3?pref:(pref&15); ctx=(((uint64_t)bk*32+ii)*16+pc)*8+st; }
        else if(mode==14){ uint64_t pc = i<=1?pref:(pref&3); ctx=(((uint64_t)bk*32+ii)*4+pc)*32+st; }
        else if(mode==15){ uint64_t pc = i<=2?pref:(pref&7); ctx=((((uint64_t)bk*32+ii)*8+pc)*32+st)*4+st2; }
        bit_enc(m, ctx, bit);
        pref=(pref<<1)|(uint64_t)bit;
    }
}
static uint64_t v2_ctx(uint32_t i){
    uint32_t pb=min_u(pb1[i],7), em=min_u(ema4[i],15), p_lb=min_u(plb[i],7), currl=min_u(rlb[i],7);
    return ((((uint64_t)pb*16+em)*8+p_lb)*8+currl)*2+changed[i];
}
// config struct
typedef struct {
    const char *name;
    int bkt_mode; // 0 v2; 1 v2+mean4; 2 v2+mean8; 3 pb31 ema plb rlb ch + mean4?; 4 mean4-based small ctx; 5 v2 + mean4 + mean16; 6 mix base v2 + rich(v2+mean4+mean8)
    int bkt_q; // quantization of mean
    int mixK;
    int extra_mode;
    int extra_state; // 0: plb7 (v2); 1: mean4; 2: ema4; 3: (plb7*32+mean4)? etc
    int use_mix_extra;
    int mixK_extra;
} Cfg;

static uint64_t bctx(Cfg *c, uint32_t i, int which){
    uint32_t pb=min_u(pb1[i],7), pb31=min_u(pb1[i],31), em=min_u(ema4[i],15), p_lb=min_u(plb[i],7), currl=min_u(rlb[i],7);
    uint32_t m4=min_u(mean4[i], c->bkt_q>0?(uint32_t)c->bkt_q-1:31u);
    uint32_t m8=min_u(mean8[i], 31u);
    uint32_t m16=min_u(mean16[i], 31u);
    uint64_t base=((((uint64_t)pb*16+em)*8+p_lb)*8+currl)*2+changed[i];
    if(which==0){ // base model
        if(c->bkt_mode==0) return base;
        if(c->bkt_mode==1) return base; // A stays v2
        if(c->bkt_mode==2) return base;
        if(c->bkt_mode==3) return ((((uint64_t)pb31*16+em)*8+p_lb)*8+currl)*2+changed[i];
        if(c->bkt_mode==4) return base;
        if(c->bkt_mode==5) return base;
        if(c->bkt_mode==6) return base;
        if(c->bkt_mode==7) return base;
        return base;
    } else { // refined model B
        if(c->bkt_mode==1) return (base*32+m4);
        if(c->bkt_mode==2) return (base*32+m8);
        if(c->bkt_mode==3) return (base*32+m4);
        if(c->bkt_mode==4) return (base*16+min_u(mean4[i],15u));
        if(c->bkt_mode==5) return (base*32+m4)*32+m16;
        if(c->bkt_mode==6) return (base*32+m4);
        if(c->bkt_mode==7) return (((((uint64_t)pb*16+em)*8+p_lb)*8+currl)*32+m4)*32+m16;
        return base;
    }
}
static uint64_t bctx_size(Cfg *c, int which){
    if(which==0) return 16384;
    if(c->bkt_mode==1) return 16384ull*32;
    if(c->bkt_mode==2) return 16384ull*32;
    if(c->bkt_mode==3) return 65536ull*32;
    if(c->bkt_mode==4) return 16384ull*16;
    if(c->bkt_mode==5) return 16384ull*32*32;
    if(c->bkt_mode==6) return 16384ull*32;
    if(c->bkt_mode==7) return 16384ull*32*32;
    return 16384;
}
static void run_cfg(Cfg *c, uint32_t *bkt, uint64_t *uarr){
    g_cost=0;
    Tree A=tnew(bctx_size(c,0),6);
    Tree B=tnew(c->bkt_mode>=1?bctx_size(c,1):1,6);
    Bits ex=bnew(2097152);
    Bits ex2=bnew(1);
    uint64_t bkt_cost=0, ex_cost=0;
    for(int64_t i=0;i<n;i++){
        uint64_t c0=g_cost;
        uint64_t cA=bctx(c,i,0);
        if(c->bkt_mode==0){ tree_enc(&A,cA,(uint32_t)bkt[i]); }
        else { uint64_t cB=bctx(c,i,1); mixed_tree_enc(&A,&B,cA,cB,(uint32_t)bkt[i],c->mixK); }
        uint64_t c1=g_cost;
        uint64_t st, st2=0;
        if(c->extra_state==0){ st=min_u(plb[i],7); st2=min_u(rlb[i],7); }
        else if(c->extra_state==1){ st=min_u(mean4[i],15); st2=min_u(plb[i],7); }
        else if(c->extra_state==2){ st=min_u(ema4[i],15); st2=min_u(plb[i],7); }
        else if(c->extra_state==3){ st=min_u(mean8[i],15); st2=min_u(plb[i],7); }
        else if(c->extra_state==4){ st=min_u(plb[i],7); st2=min_u(ema4[i],15); }
        else if(c->extra_state==5){ st=min_u(mean4[i],31); st2=min_u(plb[i],7); }
        else { st=0; st2=0; }
        enc_extra(&ex,(uint32_t)bkt[i],uarr[i],c->extra_mode,st,st2);
        bkt_cost+=c1-c0; ex_cost+=g_cost-c1;
    }
    printf("%-42s %.4f bits/line = %.0f B (bucket=%.0f B extra=%.0f B) gain=%.0f B\n",
        c->name, (double)g_cost/256.0/n, (double)g_cost/256.0/8.0,
        (double)bkt_cost/256.0/8.0, (double)ex_cost/256.0/8.0,
        (double)(85739139.2 - (double)g_cost/256.0 - 23188.3 - 18240682.1 - 12762179.0)/8.0);
    free(A.counts); free(B.counts); free(ex.counts); free(ex2.counts);
}
int main(int argc, char **argv){
    init_recip();
    const char *path = argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed";
    load(path);
    prep(0);
    uint32_t *bkt=dbkt; uint64_t *uarr=u_delta;
    Cfg cfgs[] = {
        {"v2 baseline", 0,0,0, 2,0,0,0},
        {"bkt v2+mean4 q32 mixK16", 1,32,16, 2,0,0,0},
        {"bkt v2+mean4 q32 mixK64", 1,32,64, 2,0,0,0},
        {"bkt v2+mean4 q16 mixK32", 4,16,32, 2,0,0,0},
        {"bkt v2+mean8 q32 mixK32", 2,32,32, 2,0,0,0},
        {"bkt v2+mean4+mean16 mixK32", 5,32,32, 2,0,0,0},
        {"bkt v2+mean4 q32 mixK32 + ex prefix4 mean4", 1,32,32, 13,5,0,0},
        {"bkt v2+mean4 q32 mixK32 + ex prefix3 mean4 plb", 1,32,32, 15,5,0,0},
        {"bkt v2 + ex v2 (plb)", 0,0,0, 2,0,0,0},
        {"bkt v2 + ex prefix4 mean4", 0,0,0, 13,5,0,0},
        {"bkt v2 + ex prefix3 mean4 plb", 0,0,0, 15,5,0,0},
        {"bkt v2 + ex prefix3 plb ema", 0,0,0, 12,4,0,0},
    };
    int ncfg = sizeof(cfgs)/sizeof(cfgs[0]);
    for(int k=0;k<ncfg;k++) run_cfg(&cfgs[k], bkt, uarr);
    return 0;
}
