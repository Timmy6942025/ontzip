// Base-model (ref multi + alt mid) context mixing experiments on GIAB.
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
static inline uint32_t min_u(uint32_t a,uint32_t b){ return a<b?a:b; }
static inline uint32_t dna_code(unsigned char b){ if(b=='A')return 0; if(b=='C')return 1; if(b=='G')return 2; if(b=='T')return 3; return 4; }
static uint64_t g_cost=0;
static inline void enc_bit(uint32_t p, int bit){ g_cost += COST_TAB[bit==0?p:4096-p]; }
static float squash(float x){ return 4096.0f/(1.0f+expf(-x)); }
static inline uint32_t hash32(uint32_t x){ x ^= x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16; return x; }
static uint16_t *rmatch, *mmatch;
static uint32_t g_horder=6, g_tabmask=65535, g_confcap=3; static int g_multi_only=0;
static uint16_t *mtab_alloc(uint32_t mask){ return calloc(mask+1,2); }
static inline uint32_t match_hash(uint32_t prevs[8]){
    uint64_t h=0;
    for(uint32_t k=0;k<g_horder;k++) h=h*6+prevs[k];
    return (uint32_t)(hash32((uint32_t)(h^(h>>32))) & g_tabmask);
}
typedef struct { uint32_t nctx; uint32_t *counts; } Tree;
static Tree tnew(uint32_t nctx, uint32_t nbits){ Tree t; t.nctx=nctx; t.counts=calloc((uint64_t)nctx*(1u<<nbits),4); return t; }
typedef struct { Tree t[10]; int nm; float w[4][10]; float lr; int mix; } MS;
static void ms_init(MS *ms, int ids[], int nm, float lr, int mix){
    ms->nm=nm; ms->lr=lr; ms->mix=mix;
    for(int k=0;k<nm;k++){
        uint32_t nctx=1;
        switch(ids[k]){
            case 0: nctx=186624; break;
            case 1: nctx=6ull*6*6*6*6*6*3*8; break;
            case 2: nctx=65536; break;
            case 3: nctx=6*6*6*6*3*8; break;
            case 4: nctx=6*6*6*6*3*8; break;
            case 5: nctx=1; break;
            case 6: nctx=16384; break;
            case 7: nctx=6*9*3*8; break;
            case 30: nctx=16384; break; // hash prev5+fb+idx+lb
            case 31: nctx=16384; break; // hash prev6+fb+idx+lb
            case 32: nctx=8192; break; // hash prev4+fb+idx+lb
            case 33: nctx=8192; break; // hash prev3+fb+idx+lb
            case 40: nctx=16384; break; // hash prev5 16k
            case 41: nctx=65536; break; // hash prev5 64k
            case 42: nctx=262144; break; // hash prev5 256k
            case 43: nctx=65536; break; // hash prev6 64k
            case 44: nctx=65536; break; // hash o8 64k
            case 45: nctx=65536; break; // hash prev4 64k
            case 10: nctx=125+6*6*2; break;
            case 11: nctx=125+6*6*6*2; break;
            case 12: nctx=125+6*6*6*6*2; break;
            case 13: nctx=125+6ull*6*6*6*6*2*8; break;
            case 14: nctx=125+6ull*6*6*6*6*6*2*8; break;
            case 15: nctx=125+6ull*6*6*6*6*6*6*2*8; break;
            case 16: nctx=125+6*6*6*6*2*8; break;
            case 17: nctx=125+6ull*6*6*6*6*6*2; break;
            case 18: nctx=125+6*6*6*6*2*8; break;
            case 19: nctx=125+16384; break;
            case 20: nctx=125+6*9*2*8*3; break;
            case 21: nctx=125+8192; break; // hash prev4+anchor+isf+mlen7
            case 22: nctx=125+16384; break; // hash prev5+anchor+isf+mlen7
            case 23: nctx=125+16384; break; // hash prev6+anchor+isf+mlen7
            case 24: nctx=125+16384; break; // hash prev8+anchor+isf+mlen7+typ
            case 50: nctx=125+16384; break; // hash h5m 16k
            case 51: nctx=125+65536; break; // hash h5m 64k
            case 52: nctx=125+262144; break; // hash h5m 256k
            case 53: nctx=125+65536; break; // hash h6m 64k
            case 54: nctx=125+65536; break; // hash h4m 64k
            case 55: nctx=125+65536; break; // hash h8m 64k
            case 56: nctx=125+65536; break; // hash h5m + anchorR 64k
            case 57: nctx=125+65536; break; // hash h5m + anchorL + anchorR 64k
            case 58: nctx=125+65536; break; // hash h4m + anchorL + anchorR + isf + mlen 64k
            case 59: nctx=125+65536; break; // hash h5m + anchorR + isf + mlen + typ 64k
            case 60: nctx=512; break; // ref match: pred, conf3, idx2, lb?
            case 61: nctx=125+8192; break; // mid match: pred, conf3, isf, typ, mlen7
            case 62: nctx=512; break;
        }
        ms->t[k]=tnew(nctx,3);
    }
    for(int i=0;i<4;i++) for(int k=0;k<nm;k++) ms->w[i][k]=1.0f/nm;
}
static void ms_free(MS *ms){ for(int k=0;k<ms->nm;k++) free(ms->t[k].counts); }
static inline uint32_t ctx_ref(int id, uint32_t prevs[8], uint32_t fb, uint32_t idx, uint32_t lb, uint32_t mpred, uint32_t mconf){
    uint32_t h4=((prevs[0]*6+prevs[1])*6+prevs[2])*6+prevs[3];
    switch(id){
        case 0: return (((h4*6+fb)*3+idx)*8+lb);
        case 1: { uint32_t h5=h4*6+prevs[4]; return (((h5*6+fb)*3+idx)*8+lb); }
        case 2: { uint32_t h6=h4*6+prevs[4]; h6=h6*6+prevs[5]; return hash32((((h6*6+fb)*3+idx)*8+lb)) & 16383; }
        case 3: { uint32_t h3=(prevs[0]*6+prevs[1])*6+prevs[2]; return (((h3*6+fb)*3+idx)*8+lb); }
        case 4: return ((h4*3+idx)*8+lb);
        case 5: return 0;
        case 6: { uint32_t h=h4*6+prevs[4]; h=h*6+prevs[5]; h=h*6+prevs[6]; h=h*6+prevs[7]; return hash32((((h*6+fb)*3+idx)*8+lb)) & 16383; }
        case 30: { uint32_t h5=h4*6+prevs[4]; return hash32((((h5*6+fb)*3+idx)*8+lb)) & 16383; }
        case 31: { uint32_t h6=h4*6+prevs[4]; h6=h6*6+prevs[5]; return hash32((((h6*6+fb)*3+idx)*8+lb)) & 16383; }
        case 32: return hash32((((h4*6+fb)*3+idx)*8+lb)) & 32767;
        case 33: { uint32_t h3=(prevs[0]*6+prevs[1])*6+prevs[2]; return hash32((((h3*6+fb)*3+idx)*8+lb)) & 8191; }
        case 40: { uint32_t h5=h4*6+prevs[4]; return hash32((((h5*6+fb)*3+idx)*8+lb)) & 16383; }
        case 41: { uint32_t h5=h4*6+prevs[4]; return hash32((((h5*6+fb)*3+idx)*8+lb)) & 65535; }
        case 42: { uint32_t h5=h4*6+prevs[4]; return hash32((((h5*6+fb)*3+idx)*8+lb)) & 262143; }
        case 43: { uint32_t h6=h4*6+prevs[4]; h6=h6*6+prevs[5]; return hash32((((h6*6+fb)*3+idx)*8+lb)) & 65535; }
        case 44: { uint32_t h=h4*6+prevs[4]; h=h*6+prevs[5]; h=h*6+prevs[6]; h=h*6+prevs[7]; return hash32((((h*6+fb)*3+idx)*8+lb)) & 65535; }
        case 45: return hash32((((h4*6+fb)*3+idx)*8+lb)) & 65535;
        case 60: return ((mpred*(g_confcap+1)+min_u(mconf,g_confcap))*2+min_u(idx,1))*2+(lb>1);
        case 62: return (mpred*(g_confcap+1)+min_u(mconf,g_confcap))*4+min_u(idx,2);
        case 7: {
            int pfound=0; uint32_t pred=5;
            for(int pp=1;pp<=8;pp++){
                int ok=1; int checked=0;
                for(int k=0;k<4;k++){ int j=k; if(j+pp>7) break; if(prevs[j]!=prevs[j+pp]){ok=0;break;} checked++; }
                if(ok && checked>=1){ pfound=pp; pred=prevs[pp-1]; break; }
            }
            return ((uint64_t)pred*9+pfound)*3*8+idx*8+lb;
        }
    }
    return 0;
}
static inline uint32_t ctx_mid(int id, uint32_t prevs[8], uint32_t anchor, uint32_t anchorR, uint32_t isf, uint32_t mlen, uint32_t typ, uint32_t mpred, uint32_t mconf){
    uint32_t h1=prevs[0]*6+anchor;
    uint32_t h2=(prevs[0]*6+prevs[1])*6+anchor;
    uint32_t h3=(prevs[0]*6+prevs[1])*6+prevs[2]; h3=h3*6+anchor;
    uint32_t h4=(prevs[0]*6+prevs[1])*6+prevs[2]; h4=h4*6+prevs[3]; h4=h4*6+anchor;
    uint32_t h5=h4*6+prevs[4];
    uint32_t h6=h5*6+prevs[5];
    uint32_t ml7=min_u(mlen,7);
    switch(id){
        case 10: return 125+(h1*2+isf);
        case 11: return 125+(h2*2+isf);
        case 12: return 125+(h3*2+isf);
        case 13: return 125+((h4*2+isf)*8+ml7);
        case 14: return 125+((h5*2+isf)*8+ml7);
        case 15: return 125+((h6*2+isf)*8+ml7);
        case 16: return 125+((h3*2+isf)*8+ml7);
        case 17: return 125+(h5*2+isf);
        case 18: return 125+((h3*2+isf)*8+ml7);
        case 19: { uint32_t h=h6*6+prevs[6]; h=h*6+prevs[7]; return 125+(hash32((((h*2+isf)*8+ml7)*3+typ)) & 16383); }
        case 21: return 125+(hash32(((h4*2+isf)*8+ml7)) & 8191);
        case 22: return 125+(hash32(((h5*2+isf)*8+ml7)) & 16383);
        case 23: return 125+(hash32(((h6*2+isf)*8+ml7)) & 16383);
        case 24: { uint32_t h=h6*6+prevs[6]; h=h*6+prevs[7]; return 125+(hash32((((h*2+isf)*8+ml7)*3+typ)) & 16383); }
        case 50: return 125+(hash32(((h5*2+isf)*8+ml7)) & 16383);
        case 51: return 125+(hash32(((h5*2+isf)*8+ml7)) & 65535);
        case 52: return 125+(hash32(((h5*2+isf)*8+ml7)) & 262143);
        case 53: return 125+(hash32(((h6*2+isf)*8+ml7)) & 65535);
        case 54: return 125+(hash32(((h4*2+isf)*8+ml7)) & 65535);
        case 55: { uint32_t h=h6*6+prevs[6]; h=h*6+prevs[7]; return 125+(hash32((((h*2+isf)*8+ml7)*3+typ)) & 65535); }
        case 56: return 125+(hash32((((h5*6+anchorR)*2+isf)*8+ml7)) & 65535);
        case 57: return 125+(hash32((((h5*6+anchorR)*6+anchor)*2+isf)*8+ml7) & 65535);
        case 58: return 125+(hash32((((h4*6+anchorR)*6+anchor)*2+isf)*8+ml7) & 65535);
        case 59: return 125+(hash32(((((h5*6+anchorR)*2+isf)*8+ml7)*3+typ)) & 65535);
        case 61: return 125+((((mpred*(g_confcap+1)+min_u(mconf,g_confcap))*2+isf)*3+typ)*8+ml7);
        case 20: {
            int pfound=0; uint32_t pred=5;
            for(int pp=1;pp<=8;pp++){
                int ok=1; int checked=0;
                for(int k=0;k<4;k++){ int j=k; if(j+pp>7) break; if(prevs[j]!=prevs[j+pp]){ok=0;break;} checked++; }
                if(ok && checked>=1){ pfound=pp; pred=prevs[pp-1]; break; }
            }
            return 125+((((uint64_t)pred*9+pfound)*2+isf)*8+ml7)*3+typ;
        }
    }
    return 0;
}
static int64_t nlines; static unsigned char *refbuf,*altbuf; static uint32_t *refoff,*altoff,*rlens,*alens;
static void load(const char *path){
    FILE *f=fopen(path,"r"); if(!f){perror("open");exit(1);}
    size_t cap=6000000, capbuf=32*1024*1024;
    refbuf=malloc(capbuf); altbuf=malloc(capbuf);
    refoff=malloc(cap*4); altoff=malloc(cap*4); rlens=malloc(cap*4); alens=malloc(cap*4);
    size_t rp=0,ap=0; char *line=malloc(1<<20); nlines=0;
    while(fgets(line,1<<20,f)){
        char *p0=line; char *t1=strchr(p0,'\t'); if(!t1) continue;
        char *p1=t1+1; char *t2=strchr(p1,'\t'); char *p2=t2+1;
        char *t3=strchr(p2,'\t'); if(!t3) continue; char *p3=t3+1;
        char *t4=strchr(p3,'\t'); if(!t4) continue; *t4=0; char *p4=t4+1;
        char *nl=strchr(p4,'\n'); if(nl)*nl=0;
        uint32_t rl=strlen(p3), al=strlen(p4);
        rlens[nlines]=rl; alens[nlines]=al;
        refoff[nlines]=rp; memcpy(refbuf+rp,p3,rl+1); rp+=rl+1;
        altoff[nlines]=ap; memcpy(altbuf+ap,p4,al+1); ap+=al+1;
        nlines++;
    }
    free(line); fclose(f);
    fprintf(stderr,"loaded %lld lines\n",(long long)nlines);
}
static void run_ref(const char *name, int ids[], int nm, float lr, int mix){
    g_cost=0; MS ms; ms_init(&ms, ids, nm, lr, mix);
    if(!rmatch) rmatch=mtab_alloc(g_tabmask); else memset(rmatch,0,2*(g_tabmask+1));
    uint32_t prevs[8];
    for(int64_t li=0;li<nlines;li++){
        const unsigned char *rv=refbuf+refoff[li]; uint32_t rl=rlens[li];
        for(int k=0;k<8;k++) prevs[k]=5;
        uint32_t fb=5; uint32_t lb=min_u(rl,7);
        uint32_t mconf=0;
        for(uint32_t i=0;i<rl;i++){
            uint32_t code=dna_code(rv[i]);
            uint32_t idx=(i==0)?0:((i==1)?1:2);
            uint32_t f=(i>0)?fb:5;
            if(g_multi_only && rl==1){
                uint32_t ctx0=ctx_ref(ids[0],prevs,f,idx,lb,5,0);
                uint64_t mm0=1;
                for(int bi=2;bi>=0;bi--){
                    int bit=(code>>bi)&1;
                    uint32_t pr=model_prob(ms.t[0].counts, ((uint64_t)ctx0<<3)+mm0);
                    enc_bit(pr,bit);
                    model_update(ms.t[0].counts, ((uint64_t)ctx0<<3)+mm0, bit);
                    mm0=(mm0<<1)|(uint64_t)bit;
                }
                for(int k=7;k>0;k--) prevs[k]=prevs[k-1];
                prevs[0]=code;
                continue;
            }
            uint32_t mh=match_hash(prevs);
            uint32_t mv=rmatch[mh]; uint32_t mpred=(mv?mv-1:5);
            uint32_t mconf_cur = (mpred<5 && mconf>0)?mconf:0;
            uint32_t ctxs[10]; for(int k=0;k<nm;k++) ctxs[k]=ctx_ref(ids[k],prevs,f,idx,lb,mpred,mconf_cur);
            uint64_t mm=1;
            for(int bi=2;bi>=0;bi--){
                int bit=(code>>bi)&1;
                float st[10], sum=0;
                for(int k=0;k<nm;k++){
                    uint32_t p=model_prob(ms.t[k].counts, ((uint64_t)ctxs[k]<<3)+mm);
                    float pf=(float)p/4096.0f; if(pf<1e-4f)pf=1e-4f; if(pf>1-1e-4f)pf=1-1e-4f;
                    st[k]=logf(pf/(1.0f-pf)); sum += mix? ms.w[bi][k]*st[k] : st[k]/nm;
                }
                float p1=squash(sum);
                if(p1<1)p1=1; if(p1>4095)p1=4095;
                uint32_t p0=(uint32_t)(p1+0.5f); if(p0<1)p0=1; if(p0>4095)p0=4095;
                enc_bit(p0,bit);
                if(mix && lr>0){ float err=(float)(1-bit)-p1/4096.0f; for(int k=0;k<nm;k++) ms.w[bi][k]+=lr*err*st[k]; }
                for(int k=0;k<nm;k++) model_update(ms.t[k].counts, ((uint64_t)ctxs[k]<<3)+mm, bit);
                mm=(mm<<1)|(uint64_t)bit;
            }
            if(mpred==code) mconf++; else mconf=0;
            rmatch[mh]=(uint16_t)(code+1);
            if(i==0) fb=code;
            for(int k=7;k>0;k--) prevs[k]=prevs[k-1];
            prevs[0]=code;
        }
    }
    printf("%-42s ref_base=%.0f B (gain=%.0f B)\n", name, (double)g_cost/256.0/8.0, (double)(1789995.0-(double)g_cost/256.0/8.0));
    ms_free(&ms);
}
static void run_mid(const char *name, int ids[], int nm, float lr, int mix){
    g_cost=0; MS ms; ms_init(&ms, ids, nm, lr, mix);
    if(!mmatch) mmatch=mtab_alloc(g_tabmask); else memset(mmatch,0,2*(g_tabmask+1));
    uint32_t prevs[8];
    for(int64_t li=0;li<nlines;li++){
        const unsigned char *rv=refbuf+refoff[li]; const unsigned char *av=altbuf+altoff[li];
        uint32_t rl=rlens[li], al=alens[li];
        if(rl==1 && al==1) continue;
        uint32_t p=0; uint32_t mn=rl<al?rl:al; while(p<mn && rv[p]==av[p]) p++;
        uint32_t sl=0; uint32_t mn2=(rl-p<al-p)?(rl-p):(al-p); while(sl<mn2 && rv[rl-1-sl]==av[al-1-sl]) sl++;
        uint32_t typ=(rl>1&&al==1)?0:((rl==1&&al>1)?1:2);
        uint32_t mid_len=al-p-sl;
        if(mid_len==0) continue;
        uint32_t anchor=p>0?dna_code(rv[p-1]):5;
        for(int k=0;k<8;k++) prevs[k]=5;
        prevs[0]=anchor;
        uint32_t mconf=0;
        for(uint32_t i=0;i<mid_len;i++){
            uint32_t code=dna_code(av[p+i]);
            uint32_t isf=(i==0)?1:0;
            uint32_t anchorR=(p<rl)?dna_code(rv[p]):5;
            uint32_t mh=match_hash(prevs);
            uint32_t mv=mmatch[mh]; uint32_t mpred=(mv?mv-1:5);
            uint32_t mconf_cur=(mpred<5 && mconf>0)?mconf:0;
            uint32_t ctxs[10]; for(int k=0;k<nm;k++) ctxs[k]=ctx_mid(ids[k],prevs,anchor,anchorR,isf,mid_len,typ,mpred,mconf_cur);
            uint64_t mm=1;
            for(int bi=2;bi>=0;bi--){
                int bit=(code>>bi)&1;
                float st[10], sum=0;
                for(int k=0;k<nm;k++){
                    uint32_t pr=model_prob(ms.t[k].counts, ((uint64_t)ctxs[k]<<3)+mm);
                    float pf=(float)pr/4096.0f; if(pf<1e-4f)pf=1e-4f; if(pf>1-1e-4f)pf=1-1e-4f;
                    st[k]=logf(pf/(1.0f-pf)); sum += mix? ms.w[bi][k]*st[k] : st[k]/nm;
                }
                float p1=squash(sum);
                if(p1<1)p1=1; if(p1>4095)p1=4095;
                uint32_t p0=(uint32_t)(p1+0.5f); if(p0<1)p0=1; if(p0>4095)p0=4095;
                enc_bit(p0,bit);
                if(mix && lr>0){ float err=(float)(1-bit)-p1/4096.0f; for(int k=0;k<nm;k++) ms.w[bi][k]+=lr*err*st[k]; }
                for(int k=0;k<nm;k++) model_update(ms.t[k].counts, ((uint64_t)ctxs[k]<<3)+mm, bit);
                mm=(mm<<1)|(uint64_t)bit;
            }
            if(mpred==code) mconf++; else mconf=0;
            mmatch[mh]=(uint16_t)(code+1);
            for(int k=7;k>0;k--) prevs[k]=prevs[k-1];
            prevs[0]=code;
        }
    }
    printf("%-42s alt_mid=%.0f B (gain=%.0f B)\n", name, (double)g_cost/256.0/8.0, (double)(366030.0-(double)g_cost/256.0/8.0));
    ms_free(&ms);
}
static void setm(uint32_t ho, uint32_t bits, uint32_t cc){
    g_horder=ho; g_tabmask=(1u<<bits)-1; g_confcap=cc;
}
int main(int argc,char**argv){
    init_recip(); load(argc>1?argv[1]:"corpora/wave4/bed/giab_hg001_happy.bed");
    int m51[]={51}; int m61[]={61};
    int m1[]={51,61}; int m2[]={51,61,53}; int m3[]={51,61,53,55}; int m4[]={51,61,53,54};
    int m5[]={51,61,53,11,12}; int m6[]={51,61,53,55,54,11,12}; int m7[]={51,61,53,56,57,11};
    int m8[]={51,61,53,55,54,56,57,11};
    setm(8,18,7);
    run_mid("mid h5m64+match61o8+h6m64", m2,3,0.001f,1);
    run_mid("mid 4: +h8m64", m3,4,0.001f,1);
    run_mid("mid 4: +h4m64", m4,4,0.001f,1);
    run_mid("mid 5: +p2+p3", m5,5,0.001f,1);
    run_mid("mid 7: h5m+match+h6m+h8m+h4m+p2+p3", m6,7,0.001f,1);
    run_mid("mid 6: +anchorR+LR+p2", m7,6,0.001f,1);
    run_mid("mid 8: many", m8,8,0.001f,1);
    run_mid("mid 8 lr.0005", m8,8,0.0005f,1);
    int r0[]={0}; int r1[]={0,60}; int r2[]={0,41,60}; int r3[]={0,41,60,44}; int r4[]={0,41,60,44,7};
    setm(8,18,7);
    g_multi_only=0; run_ref("ref all: v2", r0,1,0,0);
    run_ref("ref all: v2+match60", r1,2,0.001f,1);
    run_ref("ref all: v2+h5m64+match60", r2,3,0.001f,1);
    run_ref("ref all: +o8h64(44)", r3,4,0.001f,1);
    run_ref("ref all: +period(7)", r4,5,0.001f,1);
    g_multi_only=1;
    run_ref("ref multi-only: v2", r0,1,0,0);
    run_ref("ref multi-only: v2+match60", r1,2,0.001f,1);
    run_ref("ref multi-only: v2+h5m64+match60", r2,3,0.001f,1);
    run_ref("ref multi-only: +o8h64", r3,4,0.001f,1);
    run_ref("ref multi-only: +period", r4,5,0.001f,1);
    return 0;
}
