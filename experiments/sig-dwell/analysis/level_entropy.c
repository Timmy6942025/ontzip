// Entropy of dwell levels/deltas with contexts (using segmentation k=3.0 m=2 refine).
#include "common.h"
typedef struct { uint32_t len; int32_t level; double mean; } Dwell;
static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}
static double *ps1, *ps2;
static inline double sse_range(uint32_t a, uint32_t b) { double s = ps1[b]-ps1[a], ss = ps2[b]-ps2[a]; double n = (double)(b-a); return ss - s*s/n; }
static size_t segment_read(const int16_t *s, uint32_t n, double sigma, Dwell *out) {
    ps1[0]=0; ps2[0]=0;
    for (uint32_t i=0;i<n;i++){ double x=s[i]; ps1[i+1]=ps1[i]+x; ps2[i+1]=ps2[i]+x*x; }
    size_t nd=0; uint32_t start=0; double sum=s[0]; uint32_t cnt=1; int out_cnt=0;
    for (uint32_t i=1;i<n;i++){
        double mean=sum/cnt;
        if (fabs((double)s[i]-mean) > 3.0*sigma) { out_cnt++; if (out_cnt>=2) { uint32_t ns=i-out_cnt+1; if (ns>start){ out[nd].len=ns-start; out[nd].mean=sum/cnt; out[nd].level=(int32_t)llround(out[nd].mean); nd++; } start=ns; sum=0; cnt=0; for (uint32_t j=ns;j<=i;j++){ sum+=s[j]; cnt++; } out_cnt=0; continue; } } else out_cnt=0;
        sum+=s[i]; cnt++;
    }
    if (cnt>0){ out[nd].len=n-start; out[nd].mean=sum/cnt; out[nd].level=(int32_t)llround(out[nd].mean); nd++; }
    for (int it=0;it<2;it++){
        uint32_t pos=0;
        for (size_t d=0;d+1<nd;d++){
            uint32_t l1=out[d].len,l2=out[d+1].len; uint32_t b=pos+l1; int bs=0; double bc=1e300;
            for (int sh=-6;sh<=6;sh++){ int nb=(int)b+sh; if (nb<=(int)pos+1||nb>=(int)(pos+l1+l2)-1) continue; double c=sse_range(pos,(uint32_t)nb)+sse_range((uint32_t)nb,pos+l1+l2); if (c<bc){bc=c;bs=sh;} }
            if (bs){ out[d].len=(uint32_t)((int)l1+bs); out[d+1].len=(uint32_t)((int)l2-bs); }
            pos+=out[d].len;
        }
    }
    uint32_t pos=0;
    for (size_t d=0;d<nd;d++){ double sm=ps1[pos+out[d].len]-ps1[pos]; out[d].mean=sm/out[d].len; out[d].level=(int32_t)llround(out[d].mean); pos+=out[d].len; }
    return nd;
}
static double entropy_u32(const uint32_t *v, size_t n, uint32_t maxv) {
    uint32_t *cnt = calloc(maxv, sizeof(uint32_t));
    for (size_t i=0;i<n;i++){ uint32_t x=v[i]; if (x>=maxv) x=maxv-1; cnt[x]++; }
    double h=0; for (uint32_t i=0;i<maxv;i++) if (cnt[i]){ double p=(double)cnt[i]/n; h-=p*log2(p); }
    free(cnt); return h;
}
static double cond_entropy_u32(const uint32_t *v, const uint32_t *ctx, size_t n, uint32_t maxv, int nctx) {
    uint32_t *cnt = calloc((size_t)nctx*maxv, sizeof(uint32_t)); uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i=0;i<n;i++){ int c=ctx[i]; if(c<0)c=0; if(c>=nctx)c=nctx-1; uint32_t x=v[i]; if(x>=maxv)x=maxv-1; cnt[(size_t)c*maxv+x]++; tot[c]++; }
    double h=0; for (int c=0;c<nctx;c++) if (tot[c]){ double hc=0; for (uint32_t i=0;i<maxv;i++) if (cnt[(size_t)c*maxv+i]){ double p=(double)cnt[(size_t)c*maxv+i]/tot[c]; hc-=p*log2(p); } h+=hc*tot[c]; }
    free(cnt); free(tot); return h/n;
}
int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double)*c.n_reads);
    for (uint64_t r=0;r<c.n_reads;r++) sigmas[r]=read_sigma(c.sigs[r],c.lens[r]);
    size_t maxn=0; for (uint64_t r=0;r<c.n_reads;r++) if (c.lens[r]>maxn) maxn=c.lens[r];
    ps1=malloc(sizeof(double)*(maxn+2)); ps2=malloc(sizeof(double)*(maxn+2));
    Dwell *dw=malloc(sizeof(Dwell)*(maxn/2+8));
    size_t cap=8000000;
    uint32_t *dl=malloc(sizeof(uint32_t)*cap), *lv=malloc(sizeof(uint32_t)*cap), *len=malloc(sizeof(uint32_t)*cap);
    uint32_t *ctx_lv=malloc(sizeof(uint32_t)*cap), *ctx_dl=malloc(sizeof(uint32_t)*cap), *ctx_len=malloc(sizeof(uint32_t)*cap), *ctx_sign=malloc(sizeof(uint32_t)*cap);
    size_t nd_tot=0;
    for (uint64_t r=0;r<c.n_reads;r++){
        size_t nd=segment_read(c.sigs[r],c.lens[r],sigmas[r],dw);
        int32_t prev=0, prevd=0;
        for (size_t d=0;d<nd;d++){
            int32_t l=dw[d].level; int32_t delta=l-prev;
            uint32_t zz = (uint32_t)((delta>=0?2*delta:-2*delta-1) & 0xffff);
            dl[nd_tot]=zz; lv[nd_tot]=(uint32_t)(l+32768); len[nd_tot]=dw[d].len;
            int lb = l < 500 ? 0 : l < 650 ? 1 : l < 750 ? 2 : l < 850 ? 3 : l < 950 ? 4 : l < 1100 ? 5 : 6;
            ctx_lv[nd_tot]=lb;
            int pdb = prevd==0 ? 0 : abs(prevd) < 30 ? 1 : abs(prevd) < 60 ? 2 : abs(prevd) < 100 ? 3 : abs(prevd) < 150 ? 4 : abs(prevd) < 220 ? 5 : 6;
            ctx_dl[nd_tot]=pdb;
            int lenb = dw[d].len < 4 ? 0 : dw[d].len < 8 ? 1 : dw[d].len < 16 ? 2 : dw[d].len < 32 ? 3 : dw[d].len < 64 ? 4 : 5;
            ctx_len[nd_tot]=lenb;
            ctx_sign[nd_tot] = prevd > 0 ? 1 : prevd < 0 ? 2 : 0;
            prev=l; prevd=delta; nd_tot++;
        }
    }
    printf("dwells=%zu\n", nd_tot);
    printf("H(delta)=%.4f H(delta|level)=%.4f H(delta|prevdelta)=%.4f H(delta|len)=%.4f H(delta|sign)=%.4f\n",
        entropy_u32(dl,nd_tot,65536), cond_entropy_u32(dl,ctx_lv,nd_tot,65536,7), cond_entropy_u32(dl,ctx_dl,nd_tot,65536,7),
        cond_entropy_u32(dl,ctx_len,nd_tot,65536,6), cond_entropy_u32(dl,ctx_sign,nd_tot,65536,3));
    printf("H(level)=%.4f H(level|prevlevel)=%.4f\n", entropy_u32(lv,nd_tot,65536), cond_entropy_u32(lv,ctx_lv,nd_tot,65536,7));
    printf("H(len)=%.4f H(len|prevlen)=%.4f\n", entropy_u32(len,nd_tot,4096), cond_entropy_u32(len,ctx_len,nd_tot,4096,6));
    // step size distribution
    uint64_t hist[256]={0}; size_t nz=0;
    for (size_t i=0;i<nd_tot;i++){ int32_t d = (int32_t)(dl[i]>>1) * ((dl[i]&1)?-1:1); int ad=abs(d); hist[ad<255?ad:255]++; if(d!=0)nz++; }
    printf("step |delta| percentiles: ");
    size_t acc=0; int ps[7]={10,25,50,75,90,95,99}; int pi=0;
    for (int i=0;i<256 && pi<7;i++){ acc+=hist[i]; while(pi<7 && acc >= (size_t)(nd_tot*ps[pi]/100.0)){ printf("p%d=%d ", ps[pi], i); pi++; } }
    printf("\nzero steps: %.4f\n", (double)hist[0]/nd_tot);
    return 0;
}
