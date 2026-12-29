// DNA (ref/alt) model experiments on GIAB BED5, exact adaptive cost.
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
static inline uint32_t dna_code(unsigned char b){ if(b=='A')return 0; if(b=='C')return 1; if(b=='G')return 2; if(b=='T')return 3; return 4; }

static int64_t *starts,*ends; static int32_t *rlens,*alens; static uint32_t *cid; static int64_t n; static int nchrom=0; static char cnames[64][64];
static unsigned char *refbuf,*altbuf; static uint32_t *refoff,*altoff;
static int chrom_id(const char*s){ for(int i=0;i<nchrom;i++) if(!strcmp(cnames[i],s)) return i; strcpy(cnames[nchrom],s); return nchrom++; }
static void load(const char *path){
    FILE *f=fopen(path,"r"); if(!f){perror("open");exit(1);} 
    size_t cap=6000000;
    starts=malloc(cap*8); ends=malloc(cap*8); rlens=malloc(cap*4); alens=malloc(cap*4); cid=malloc(cap*4);
    refoff=malloc(cap*4); altoff=malloc(cap*4);
    size_t capbuf=32*1024*1024; refbuf=malloc(capbuf); altbuf=malloc(capbuf);
    size_t rp=0,ap=0; char *line=malloc(1<<20); n=0;
    while(fgets(line,1<<20,f)){
        char *p0=line; char *t1=strchr(p0,'\t'); if(!t1) continue; *t1=0; char *p1=t1+1;
        char *t2=strchr(p1,'\t'); *t2=0; char *p2=t2+1;
        char *t3=strchr(p2,'\t'); if(!t3){continue;} *t3=0; char *p3=t3+1;
        char *t4=strchr(p3,'\t'); if(!t4) continue; *t4=0; char *p4=t4+1;
        char *nl=strchr(p4,'\n'); if(nl)*nl=0;
        starts[n]=atoll(p1); ends[n]=atoll(p2); cid[n]=chrom_id(p0);
        rlens[n]=strlen(p3); alens[n]=strlen(p4);
        refoff[n]=rp; memcpy(refbuf+rp,p3,rlens[n]+1); rp+=rlens[n]+1;
        altoff[n]=ap; memcpy(altbuf+ap,p4,alens[n]+1); ap+=alens[n]+1;
        n++;
    }
    free(line); fclose(f);
    fprintf(stderr,"loaded %lld lines %d chroms\n",(long long)n,nchrom);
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
typedef struct { uint32_t *counts; } Bits;
static Bits bnew(uint64_t nctx){ Bits b; b.counts=calloc(nctx,4); return b; }
static inline void bit_enc(Bits *m,uint64_t ctx,int bit){
    uint32_t p=model_prob(m->counts,ctx); enc_bit(p,bit); model_update(m->counts,ctx,bit);
}
static inline uint64_t extra_ctx0(uint32_t bucket, uint32_t i){ return (uint64_t)min_u(bucket,31)*32+min_u(i,31); }
static void enc_extra(Bits *m, uint32_t bucket, uint64_t u, int mode, uint64_t st){
    if(bucket<2) return;
    uint64_t extra=u-(1ull<<(bucket-1)); uint32_t eb=bucket-1; uint64_t pref=0;
    for(uint32_t i=0;i<eb;i++){
        int bit=(int)((extra>>(eb-1-i))&1);
        uint64_t ctx;
        if(mode==0) ctx=extra_ctx0(bucket,i);
        else if(mode==1) ctx=extra_ctx0(bucket,i)*8+st;
        else if(mode==2) ctx=extra_ctx0(bucket,i)*16+st;
        else ctx=extra_ctx0(bucket,i);
        bit_enc(m,ctx,bit); pref=(pref<<1)|(uint64_t)bit;
    }
}
static int64_t N;
static uint32_t *rlb_arr,*alb_arr,*plb_arr,*palb_arr;
static void prep_lens(){
    rlb_arr=malloc(n*4); alb_arr=malloc(n*4); plb_arr=malloc(n*4); palb_arr=malloc(n*4);
    for(int64_t i=0;i<n;i++){
        rlb_arr[i]=bit_length(zigzag(rlens[i]));
        alb_arr[i]=bit_length(zigzag(alens[i]));
        plb_arr[i]= i>0? rlb_arr[i-1]:0;
        palb_arr[i]= i>0? alb_arr[i-1]:0;
    }
}
typedef struct {
    const char *name;
    int refbase; // 0 v2; 1 prev4,idx,lb (no fb); 2 prev3,fb,idx,lb; 3 prev5,fb,idx,lb; 4 prev4,fb,lb; 5 prev4,fb,idx (no lb); 6 v2 + gc?
    int altmid;  // 0 v2 prev1,anchor,isf; 1 prev2,anchor,isf; 2 prev3,anchor,isf; 3 prev2,prev3?; 4 prev2,anchor,isf,mlen; 5 prev1..4,anchor,isf
    int altsnp;  // 0 v2 ref*25+last_ref*5+last_alt; 1 ref only; 2 ref*6+last_alt; 3 ref*6+last_ref; 4 ref*6+chrom?; 5 ref*25+last_alt*5+last_ref
    int reflen;  // 0 v2 ctx=(prev7,prev2_7), extra mode0; 1 ctx=(prev15,prev2_15,prev3_7); 2 ctx=(prev7,prev2_7,changed); 3 v2 + extra mode1 state
    int altlen;  // 0 v2 ctx=((prev7,prev2_7)*2+changed)*2+(rl==1); 1 ctx=(rl bucket(16), prev7, prev2_7, changed); 2 ctx=(rl exact clipped 15, prev7, prev2_7, changed)
    int gc_ctx;  // 0 off; 1 rl==1 ref base ctx = gc_bin (16); 2 gc_bin*2+prevbase? 
} Cfg;
static void run(Cfg *c){
    g_cost=0;
    // model sizes
    uint64_t refbase_n=186624, reflen_n=64, altlen_n=256;
    if(c->refbase==1) refbase_n=6*6*6*6*3*8;
    if(c->refbase==2) refbase_n=6*6*6*6*3*8;
    if(c->refbase==3) refbase_n=6ull*6*6*6*6*6*3*8;
    if(c->refbase==4) refbase_n=6ull*6*6*6*6*8;
    if(c->refbase==5) refbase_n=6ull*6*6*6*6*3;
    if(c->refbase==6) refbase_n=186624*16;
    if(c->refbase==7) refbase_n=6ull*6*6*6*6*6*6*3*8; // prev6+fb+idx+lb = 6^7*3*8=6.7M? 6^7=279936*24=6.7M ctx *8 nodes=53M*4B=215MB too big? ok test
    if(c->reflen==1) reflen_n=2048;
    if(c->reflen==2) reflen_n=64*2;
    if(c->altlen==1) altlen_n=15*8*8*2; // rlb 0..15? actually min(rlb,15) 0..15 => 16*8*8*2=2048
    if(c->altlen==1) altlen_n=16*8*8*2;
    if(c->altlen==2) altlen_n=16*8*8*2;
    if(c->altlen==3) altlen_n=16*8*8*2*2; // rl,prev7,prev2,ch,rl==1
    Tree ref_len_t = tnew(reflen_n,6);
    Bits ref_len_ex = bnew(1024);
    Tree ref_base_t = tnew(refbase_n,3);
    Tree alt_len_t = tnew(altlen_n,6);
    Bits alt_len_ex = bnew(1024);
    Tree alt_snp_t = tnew(256,3);
    Tree alt_base_t = tnew(256,3); // mid + snp combined as v2 (snp ctx 0..124, mid ctx 125..)
    Tree alt_p_t = tnew(24,5);
    Tree alt_s_t = tnew(24,5);
    if(c->altmid>=1){
        // mid needs more ctx: reuse alt_base_t sized for 125+ctx; recreate larger
        free(alt_base_t.counts);
        uint64_t need=125;
        if(c->altmid==1) need=125+6*6*6*2;
        if(c->altmid==2) need=125+6*6*6*6*2;
        if(c->altmid==3) need=125+6*6*6*6*2;
        if(c->altmid==4) need=125+6*6*6*2*8;
        if(c->altmid==5) need=125+6*6*6*6*6*2;
        if(c->altmid==6) need=125+6*6*6*6*6*2*8;
        if(c->altmid==7) need=125+6ull*6*6*6*6*6*2;
        if(c->altmid==8) need=125+6ull*6*6*6*6*6*6*2;
        if(c->altmid==9) need=125+6*6*6*6*6*2*8;
        if(c->altmid==10) need=125+6ull*6*6*6*6*6*2*8;
        if(c->altmid==11) need=125+6ull*6*6*6*6*6*2*8*3;
        if(c->altmid==12) need=125+6ull*6*6*6*6*8;
        if(c->altmid==13) need=125+6ull*6*6*6*6*2*4;
        if(c->altmid==14) need=125+6ull*6*6*6*6*6*6*2*8;
        if(c->altmid==15) need=125+6ull*6*6*6*6*6*2*8*4;
        if(c->altmid==16) need=125+6ull*6*6*6*6*2*8*3;
        alt_base_t = tnew(need,3);
    }
    if(c->altsnp==1 || c->altsnp==2 || c->altsnp==3){
        // separate SNP table of size 5 or 36; keep alt_base_t for mid only
        free(alt_snp_t.counts);
        alt_snp_t = tnew(c->altsnp==1?6:(c->altsnp==2?36:36),3);
    }
    uint32_t dna_prev_len_bucket=0, dna_prev2_len_bucket=0;
    uint32_t alt_prev_len_bucket=0, alt_prev2_len_bucket=0;
    uint32_t alt_prev_val=0, alt_prev2=0, last_ref=0, last_alt=0;
    uint32_t st_prev_len_bucket=0, st_prev2_len_bucket=0;
    uint64_t ref_len_cost=0, ref_base_cost=0, alt_len_cost=0, alt_snp_cost=0, alt_ps_cost=0, alt_mid_cost=0;
    // gc EMA state: causal GC fraction over previous ref bases, quantized 16 bins (0..15)
    uint32_t gc_acc=0, gc_n=0; // gc_acc scaled: sum of gc (0..16) per base
    for(int64_t li=0; li<n; li++){
        const unsigned char *rv=refbuf+refoff[li]; const unsigned char *av=altbuf+altoff[li];
        uint32_t rl=rlens[li], al=alens[li];
        // ref len
        {
            uint64_t u=zigzag(rl); uint32_t bucket=bit_length(u);
            uint64_t ctx;
            if(c->reflen==1) ctx=((uint64_t)min_u(dna_prev_len_bucket,15)*16+min_u(dna_prev2_len_bucket,15))*8+min_u(st_prev_len_bucket,7);
            else if(c->reflen==2) ctx=((uint64_t)min_u(dna_prev_len_bucket,7)*8+min_u(dna_prev2_len_bucket,7))*2+((li>0 && cid[li]!=cid[li-1])?1:0);
            else ctx=(uint64_t)min_u(dna_prev_len_bucket,7)*8+min_u(dna_prev2_len_bucket,7);
            uint64_t c0=g_cost;
            tree_enc(&ref_len_t,ctx,bucket);
            uint32_t state=min_u(dna_prev_len_bucket,3);
            if(c->reflen==3) enc_extra(&ref_len_ex,bucket,u,1,state); else enc_extra(&ref_len_ex,bucket,u,0,0);
            ref_len_cost += g_cost-c0;
            dna_prev2_len_bucket=dna_prev_len_bucket; dna_prev_len_bucket=bucket;
        }
        // ref base
        {
            uint64_t c0=g_cost;
            uint32_t prevb=5,prev2b=5,prev3b=5,prev4b=5,prev5b=5,prev6b=5,firstb=5;
            uint64_t lb=min_u(rl,7);
            uint32_t gcbin = gc_n>0 ? (uint32_t)((gc_acc*15)/gc_n) : 7; // 0..15
            if(gcbin>15) gcbin=15;
            for(uint32_t i=0;i<rl;i++){
                uint32_t code=dna_code(rv[i]);
                uint64_t idxc=(i==0)?0:((i==1)?1:2);
                uint32_t fb=(i>0)?firstb:5;
                uint64_t ctxb;
                uint64_t h4 = ((uint64_t)prevb*6+prev2b);
                h4 = h4*6+prev3b;
                h4 = h4*6+prev4b;
                uint64_t h3 = ((uint64_t)prevb*6+prev2b);
                h3 = h3*6+prev3b;
                uint64_t h5 = h4*6+prev5b;
                if(c->refbase==0) ctxb=(((h4*6+fb)*3+idxc)*8+lb);
                else if(c->refbase==1) ctxb=((h4*3+idxc)*8+lb);
                else if(c->refbase==2) ctxb=(((h3*6+fb)*3+idxc)*8+lb);
                else if(c->refbase==3) ctxb=(((h5*6+fb)*3+idxc)*8+lb);
                else if(c->refbase==4) ctxb=(((h4*6+fb)*8+lb));
                else if(c->refbase==5) ctxb=((h4*6+fb)*3+idxc);
                else if(c->refbase==6) {
                    uint64_t base=(((h4*6+fb)*3+idxc)*8+lb);
                    ctxb=base*16+gcbin;
                } else if(c->refbase==7) {
                    uint64_t h6 = h5*6+prev5b; // wait prev5 used twice; build explicit prev6
                    (void)h6;
                    uint64_t hh = ((uint64_t)prevb*6+prev2b)*6+prev3b; hh=hh*6+prev4b; hh=hh*6+prev5b; hh=hh*6+prev6b;
                    ctxb=(((hh*6+fb)*3+idxc)*8+lb);
                } else ctxb=0;
                tree_enc(&ref_base_t,ctxb,code);
                if(i==0) firstb=code;
                prev6b=prev5b; prev5b=prev4b; prev4b=prev3b; prev3b=prev2b; prev2b=prevb; prevb=code;
                // update GC state after base
                uint32_t isgc=(code==1||code==2)?1:0;
                gc_acc += isgc*16; gc_n += 1;
                if(gc_n >= 64){ gc_acc = (gc_acc*3)/4; gc_n = (gc_n*3)/4; } // decay
            }
            ref_base_cost += g_cost-c0;
        }
        // alt len
        {
            uint64_t u=zigzag(al); uint32_t bucket=bit_length(u);
            uint64_t ctx;
            if(c->altlen==1) ctx=((((uint64_t)min_u(rlb_arr[li],15)*8+min_u(alt_prev_len_bucket,7))*8+min_u(alt_prev2_len_bucket,7))*2+((li>0&&cid[li]!=cid[li-1])?1:0));
            else if(c->altlen==2) ctx=((((uint64_t)min_u(rl,15)*8+min_u(alt_prev_len_bucket,7))*8+min_u(alt_prev2_len_bucket,7))*2+((li>0&&cid[li]!=cid[li-1])?1:0));
            else if(c->altlen==3) ctx=(((((uint64_t)min_u(rl,15)*8+min_u(alt_prev_len_bucket,7))*8+min_u(alt_prev2_len_bucket,7))*2+((li>0&&cid[li]!=cid[li-1])?1:0))*2+(rl==1?1:0));
            else ctx=(((uint64_t)min_u(alt_prev_len_bucket,7)*8+min_u(alt_prev2_len_bucket,7))*2+((li>0&&cid[li]!=cid[li-1])?1:0))*2+(rl==1?1:0);
            uint64_t c0=g_cost;
            tree_enc(&alt_len_t,ctx,bucket);
            uint32_t state=min_u(alt_prev_len_bucket,3);
            enc_extra(&alt_len_ex,bucket,u,0,0);
            alt_len_cost += g_cost-c0;
            alt_prev2_len_bucket=alt_prev_len_bucket; alt_prev_len_bucket=bucket;
        }
        // alt content
        if(rl==1 && al==1){
            uint64_t c0=g_cost;
            uint32_t ref_code=dna_code(rv[0]); uint32_t alt_code=dna_code(av[0]);
            if(c->altsnp==0){ uint64_t ctxb=(uint64_t)ref_code*25+(uint64_t)last_ref*5+last_alt; tree_enc(&alt_base_t,ctxb,alt_code); }
            else if(c->altsnp==1){ tree_enc(&alt_snp_t,ref_code,alt_code); }
            else if(c->altsnp==2){ tree_enc(&alt_snp_t,(uint64_t)ref_code*6+last_alt,alt_code); }
            else if(c->altsnp==3){ tree_enc(&alt_snp_t,(uint64_t)ref_code*6+last_ref,alt_code); }
            else if(c->altsnp==5){ uint64_t ctxb=(uint64_t)ref_code*25+(uint64_t)last_alt*5+last_ref; tree_enc(&alt_base_t,ctxb,alt_code); }
            alt_snp_cost += g_cost-c0;
        } else {
            uint64_t c0=g_cost;
            uint32_t p=0; uint32_t mn=rl<al?rl:al;
            while(p<mn && rv[p]==av[p]) p++;
            uint32_t sl=0; uint32_t nr=rl-p, na=al-p; uint32_t mn2=nr<na?nr:na;
            while(sl<mn2 && rv[rl-1-sl]==av[al-1-sl]) sl++;
            uint64_t typ=(rl>1&&al==1)?0:((rl==1&&al>1)?1:2);
            uint64_t pctx=typ*8+min_u(alt_prev_val,7);
            tree_enc(&alt_p_t,pctx,p);
            uint64_t sctx=typ*8+min_u(alt_prev2,7);
            tree_enc(&alt_s_t,sctx,sl);
            alt_prev_val=p; alt_prev2=sl;
            uint64_t c1=g_cost; alt_ps_cost += c1-c0;
            uint32_t mid_len=al-p-sl;
            uint32_t anchor=p>0?dna_code(rv[p-1]):5;
            uint32_t prevb=anchor, prev2b=5, prev3b=5, prev4b=5, prev5b=5, prev6b=5;
            for(uint32_t i=0;i<mid_len;i++){
                uint32_t code=dna_code(av[p+i]);
                uint64_t isf=(i==0)?1:0;
                uint64_t ctxb;
                uint64_t h1 = (uint64_t)prevb*6+anchor;
                uint64_t h2 = ((uint64_t)prevb*6+prev2b)*6+anchor;
                uint64_t h3 = ((uint64_t)prevb*6+prev2b)*6+prev3b; h3 = h3*6+anchor;
                uint64_t h4 = ((uint64_t)prevb*6+prev2b)*6+prev3b; h4 = h4*6+prev4b; h4 = h4*6+anchor;
                uint64_t h5 = ((uint64_t)prevb*6+prev2b)*6+prev3b; h5 = h5*6+prev4b; h5 = h5*6+prev5b; h5 = h5*6+anchor;
                uint64_t h6 = ((uint64_t)prevb*6+prev2b)*6+prev3b; h6 = h6*6+prev4b; h6 = h6*6+prev5b; h6 = h6*6+prev6b; h6 = h6*6+anchor;
                uint64_t ml7 = min_u(mid_len,7);
                if(c->altmid==0) ctxb=125+((h1*2+isf));
                else if(c->altmid==1) ctxb=125+((h2*2+isf));
                else if(c->altmid==2) ctxb=125+((h3*2+isf));
                else if(c->altmid==3) ctxb=125+((h3*2+isf));
                else if(c->altmid==4) ctxb=125+(((h2*2+isf)*8+ml7));
                else if(c->altmid==5) ctxb=125+((h4*2+isf));
                else if(c->altmid==6) ctxb=125+(((h4*2+isf)*8+ml7));
                else if(c->altmid==7) ctxb=125+((h5*2+isf));
                else if(c->altmid==8) ctxb=125+((h6*2+isf));
                else if(c->altmid==9) ctxb=125+(((h4*2+isf)*8+min_u(mid_len,15)));
                else if(c->altmid==10) ctxb=125+(((h5*2+isf)*8+ml7));
                else if(c->altmid==11) ctxb=125+((((h4*2+isf)*8+ml7)*3+typ));
                else if(c->altmid==12) ctxb=125+((h4*8+ml7));
                else if(c->altmid==13) ctxb=125+(((h4*2+isf)*4+min_u(mid_len,3)));
                else if(c->altmid==14) ctxb=125+(((h6*2+isf)*8+ml7));
                else if(c->altmid==15) ctxb=125+((((h4*2+isf)*8+ml7)*4+min_u(mid_len/2,3)));
                else if(c->altmid==16) ctxb=125+((((h4*2+isf)*8+ml7)*3+typ));
                else ctxb=125+((h4*2+isf));
                tree_enc(&alt_base_t,ctxb,code);
                prev6b=prev5b; prev5b=prev4b; prev4b=prev3b; prev3b=prev2b; prev2b=prevb; prevb=code;
            }
            alt_mid_cost += g_cost-c1;
        }
        last_ref=dna_code(rv[rl-1]); last_alt=dna_code(av[al-1]);
        uint32_t lb=bit_length(zigzag((int64_t)rl));
        st_prev2_len_bucket=st_prev_len_bucket; st_prev_len_bucket=lb;
    }
    double tot=(double)g_cost/256.0;
    printf("%-34s total=%.0f B (ref_len=%.0f ref_base=%.0f alt_len=%.0f alt_snp=%.0f ps=%.0f mid=%.0f) gain=%.0f B\n",
        c->name, tot/8.0, (double)ref_len_cost/256.0/8.0,(double)ref_base_cost/256.0/8.0,(double)alt_len_cost/256.0/8.0,
        (double)alt_snp_cost/256.0/8.0,(double)alt_ps_cost/256.0/8.0,(double)alt_mid_cost/256.0/8.0,
        (double)(18240682.1+12762179.0 - tot)/8.0);
    free(ref_len_t.counts); free(ref_len_ex.counts); free(ref_base_t.counts);
    free(alt_len_t.counts); free(alt_len_ex.counts); free(alt_snp_t.counts); free(alt_base_t.counts);
    free(alt_p_t.counts); free(alt_s_t.counts);
}
int main(int argc,char**argv){
    init_recip(); load(argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed"); prep_lens();
    Cfg cfgs[] = {
        {"v2 baseline",0,0,0,0,0,0},
        {"altmid prev4,anchor,isf,mlen7",0,6,0,0,0,0},
        {"altmid prev5,anchor,isf,mlen7",0,10,0,0,0,0},
        {"altmid prev4,anchor,isf,mlen7,typ",0,11,0,0,0,0},
        {"altmid prev4,anchor,mlen7 (no isf)",0,12,0,0,0,0},
        {"altmid prev4,anchor,isf,mlen3",0,13,0,0,0,0},
        {"altmid prev6,anchor,isf,mlen7",0,14,0,0,0,0},
        {"altmid prev4,anchor,isf,mlen7+mlen/2",0,15,0,0,0,0},
        {"combo: mid11 + snp ref + refbase prev5",3,11,1,0,0,0},
        {"combo: mid10 + snp ref + refbase prev5",3,10,1,0,0,0},
    };
    int nc=sizeof(cfgs)/sizeof(cfgs[0]);
    for(int i=0;i<nc;i++) run(&cfgs[i]);
    return 0;
}
