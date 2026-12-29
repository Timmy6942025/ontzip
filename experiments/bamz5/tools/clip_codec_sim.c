// Simulate proposed clip coding streams exactly (range coder + zstd meta/literal)
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <zstd.h>
#include <math.h>
#include "bamz2_common.h"

typedef struct { uint32_t off, len, strand, contig, rstart, rlen, pn; const uint8_t *path; } Seg;
static uint8_t *rd_file(const char *p, size_t *n) { FILE*f=fopen(p,"rb"); if(!f){perror(p);exit(1);} fseek(f,0,SEEK_END); long l=ftell(f); fseek(f,0,SEEK_SET); uint8_t*b=malloc(l); fread(b,1,l,f); fclose(f); *n=l; return b; }
static inline uint8_t nib_code(uint8_t n) { static const uint8_t t[16]={0,0,1,1,2,2,2,2,3,3,3,3,3,3,3,4}; return t[n&15]; }
static inline uint8_t comp_nib(uint8_t n) { return (uint8_t)(((n&1)<<3)|((n&2)<<1)|((n&4)>>1)|((n&8)>>3)); }
static inline uint8_t base_code(uint8_t c) { if(c=='A')return 0; if(c=='C')return 1; if(c=='G')return 2; if(c=='T')return 3; return 4; }
static int cmp_seg(const void *a, const void *b) { const Seg *x=a,*y=b; return (x->off>y->off)-(x->off<y->off); }
static uint8_t *ref; static size_t ref_len;
static void load_ref(const char *path) {
    size_t n; uint8_t *b=rd_file(path,&n); ref=malloc(n+1); ref_len=0; int in=0;
    for (size_t i=0;i<n;i++){ if(b[i]=='>'){ in=0; while(i<n&&b[i]!='\n')i++; in=1; continue;} if(in){ uint8_t c=b[i]; if(c==' '||c=='\t'||c=='\n'||c=='\r') continue; if(c>='a'&&c<='z')c-=32; ref[ref_len++]=c; } }
    free(b);
}
static uint8_t *clip_packed; static size_t clip_packed_len;
static inline uint8_t get_nib(uint32_t pos) { uint8_t b=clip_packed[pos>>1]; return (pos&1)?(b&15):(b>>4); }
static inline void wr_varint(Buf *b, uint64_t v) { buf_put_varint(b, v); }
static inline uint64_t zz(int64_t v) { return zigzag64(v); }

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: %s segdump clip.packed ref.fna total_clip [minlen]\n", argv[0]); return 1; }
    const char *dpath=argv[1], *cpath=argv[2], *rpath=argv[3]; uint32_t total_clip=(uint32_t)strtoul(argv[4],NULL,10); uint32_t minlen=argc>5?(uint32_t)atoi(argv[5]):32;
    size_t dn; uint8_t *db=rd_file(dpath,&dn);
    Seg *segs=NULL; int nseg=0, cap=0; size_t p=0;
    while (p+28<=dn) {
        uint32_t h[7]; memcpy(h, db+p, 28); p+=28; if (p+h[6]>dn) break;
        if (h[1] < minlen) { p+=h[6]; continue; }
        if (nseg==cap){ cap=cap?cap*2:1024; segs=realloc(segs,sizeof(Seg)*cap); }
        segs[nseg++]=(Seg){h[0],h[1],h[2],h[3],h[4],h[5],h[6],db+p}; p+=h[6];
    }
    qsort(segs, nseg, sizeof(Seg), cmp_seg);
    clip_packed=rd_file(cpath,&clip_packed_len);
    load_ref(rpath);
    fprintf(stderr, "segs %d total_clip %u ref %zu\n", nseg, total_clip, ref_len);
    // literal stream
    Buf lit_nibs; buf_init(&lit_nibs, total_clip);
    Buf meta; buf_init(&meta, nseg*16+1024);
    int64_t last_end[256]; for (int i=0;i<256;i++) last_end[i]=0;
    uint32_t prev_end=0;
    uint32_t lit_count=0;
    for (int si=0; si<nseg; si++) {
        Seg *s=&segs[si];
        uint32_t gap = s->off - prev_end;
        for (uint32_t pos=prev_end; pos<s->off; pos++) buf_put(&lit_nibs, get_nib(pos));
        lit_count += gap;
        wr_varint(&meta, gap); wr_varint(&meta, s->len); wr_varint(&meta, s->rlen);
        wr_varint(&meta, (s->contig<<1)|s->strand);
        int64_t delta = (int64_t)s->rstart - last_end[s->contig & 255];
        wr_varint(&meta, zz(delta));
        last_end[s->contig & 255] = (int64_t)s->rstart + s->rlen;
        prev_end = s->off + s->len;
    }
    for (uint32_t pos=prev_end; pos<total_clip; pos++) buf_put(&lit_nibs, get_nib(pos));
    lit_count += total_clip - prev_end;
    // pack literal
    Buf litp; buf_init(&litp, (lit_nibs.len+1)/2+16);
    for (size_t i=0;i<lit_nibs.len;i+=2) { uint8_t hi=lit_nibs.p[i]; uint8_t lo=(i+1<lit_nibs.len)?lit_nibs.p[i+1]:0; buf_put(&litp,(uint8_t)((hi<<4)|lo)); }
    size_t lcap=ZSTD_compressBound(litp.len); uint8_t *lc=malloc(lcap); size_t lz=ZSTD_compress(lc,lcap,litp.p,litp.len,19);
    size_t mcap=ZSTD_compressBound(meta.len); uint8_t *mc=malloc(mcap); size_t mz=ZSTD_compress(mc,mcap,meta.p,meta.len,19);
    // range stream
    Buf rc; buf_init(&rc, 1<<16); BEnc ce; benc_init(&ce,&rc);
    uint32_t *recip = (uint32_t*)malloc(4*4100); for(int i=0;i<4100;i++) recip[i]=(uint32_t)((1u<<24)/(2*i+2));
    uint32_t *ev_counts = calloc(20*4,4);
    uint32_t *match_counts = calloc(2048,4);
    uint32_t *mm_counts = calloc(5*8*64*8,4);
    uint32_t *lit_counts = calloc(25*8*64*8,4);
    uint32_t *mm2_counts = calloc(5*8*64*8,4); // inserted bases lit model
    // stats
    uint64_t mcols=0, mmc=0, ic=0, dc=0, evbits_events=0;
    // We measure bit counts by tracking range coder bytes not separable; use a parallel bit counter? Simpler: track rough via model_prob before update for each call by helper functions wrapping; implement wrappers below.
    double bits_ev=0, bits_mmflag=0, bits_mmtree=0, bits_lit=0;
    #define EBIT(p,bit) do { double _p=((bit)?(4096-(p)):(p)); if(_p<1)_p=1; if(_p>4095)_p=4095; bits_ev += -log2(_p/4096.0); benc_bit(&ce,p,bit); } while(0)
    #define ETREE(cnts, base, nb, sym) do { uint64_t _m=1; for(int _i=(nb)-1;_i>=0;_i--){ uint8_t _b=((sym)>>_i)&1; uint64_t _idx=(base)+_m; uint32_t _p=model_prob(cnts,_idx,recip); double _q=_b?(4096-_p):_p; if(_q<1)_q=1; if(_q>4095)_q=4095; bits_ev += -log2(_q/4096.0); benc_bit(&ce,_p,_b); model_update(cnts,_idx,_b,4096); _m=(_m<<1)|_b; } } while(0)
    #define MTREE(cnts, base, nb, sym, bitsacc) do { uint64_t _m=1; for(int _i=(nb)-1;_i>=0;_i--){ uint8_t _b=((sym)>>_i)&1; uint64_t _idx=(base)+_m; uint32_t _p=model_prob(cnts,_idx,recip); double _q=_b?(4096-_p):_p; if(_q<1)_q=1; if(_q>4095)_q=4095; bitsacc += -log2(_q/4096.0); benc_bit(&ce,_p,_b); model_update(cnts,_idx,_b,4096); _m=(_m<<1)|_b; } } while(0)
    #define MBIT(cnts, idx, bit, bitsacc) do { uint32_t _p=model_prob(cnts,idx,recip); double _q=(bit)?(4096-_p):_p; if(_q<1)_q=1; if(_q>4095)_q=4095; bitsacc += -log2(_q/4096.0); benc_bit(&ce,_p,bit); model_update(cnts,idx,bit,4096); } while(0)
    uint64_t strand_m[2]={0}, strand_mm[2]={0}, strand_cols[2]={0};
    for (int si=0; si<nseg; si++) {
        Seg *s=&segs[si]; const uint8_t *path=s->path;
        uint32_t seq_t=0, ref_t=0;
        int64_t rp=s->rstart;
        int prev_op=3; uint32_t prev1=0,prev2=0,prev_mm=0,prev2_mm=0,prev_indel=0; uint32_t mm_hist=0; int last_mm_pos=-1000000;
        while (seq_t < s->len || ref_t < s->rlen) {
            int op = path[seq_t + ref_t]; // path columns: seq+ref consumed = column index? Only if M consumes both => col index = seq_t + ref_t - (#M)? WRONG: col index is count of columns processed, not seq_t+ref_t.
            (void)op;
            break;
        }
        // Need column index separately; path length = number of columns; traverse path directly
        uint32_t col=0; seq_t=0; ref_t=0; prev_op=3; uint64_t dbg_mat=0, dbg_mm=0;
        while (col < s->pn) {
            int op = path[col];
            int forced = 0;
            if (seq_t == s->len) { op = 2; forced = 1; } // D
            else if (ref_t == s->rlen) { op = 1; forced = 1; } // I
            if (!forced) {
                int refbase = (rp < (int64_t)ref_len) ? base_code(ref[rp]) : 4;
                int ctx = prev_op*5 + refbase;
                ETREE(ev_counts, ctx*4, 2, op);
            }
            if (op == 0) { // M
                uint32_t seq_pos_orig = s->strand ? (s->off + s->len - 1 - seq_t) : (s->off + seq_t);
                uint8_t nib = get_nib(seq_pos_orig);
                uint32_t bcode = nib_code(nib);
                if (s->strand && bcode < 4) bcode = 3 - bcode;
                int refbase = (rp < (int64_t)ref_len) ? base_code(ref[rp]) : 4;
                if (refbase < 4) {
                    mcols++;
                    int mm8 = __builtin_popcount(mm_hist & 255); if (mm8 > 7) mm8 = 7;
                    int dist = (int)seq_t - last_mm_pos;
                    int dist_b = dist<=0?0:(dist==1?1:(dist<=3?2:(dist<=7?3:(dist<=15?4:(dist<=31?5:(dist<=63?6:7))))));
                    uint32_t base_ctx = ((prev_mm*2+prev2_mm)*2+prev_indel)*4 + refbase;
                    uint32_t ctx = (base_ctx*8+mm8)*8+dist_b;
                    uint8_t is_mm = (bcode == (uint32_t)refbase) ? 0 : 1;
                    MBIT(match_counts, ctx, is_mm, bits_mmflag);
                    prev2_mm=prev_mm; prev_indel=0;
                    mm_hist=(mm_hist<<1)|is_mm;
                    if (is_mm==0) { dbg_mat++; prev_mm=0; prev2=prev1; prev1=refbase; }
                    else {
                        mmc++; dbg_mm++; prev_mm=1; last_mm_pos=(int)seq_t;
                        uint32_t rbm1 = (rp>0)?base_code(ref[rp-1]):4;
                        uint32_t rbp1 = (rp+1<(int64_t)ref_len)?base_code(ref[rp+1]):4;
                        int refk3 = (rbm1<4 && rbp1<4) ? (int)((rbm1*4+refbase)*4+rbp1) : 64;
                        uint64_t base = ((uint64_t)(refbase*8)*64 + (uint64_t)(refk3<64?refk3:0))*8;
                        MTREE(mm_counts, base, 3, bcode, bits_mmtree);
                        if (bcode == 4) benc_raw_bits(&ce, nib, 4);
                        prev2=prev1; prev1=bcode;
                    }
                } else {
                    uint32_t lctx = prev2*5+prev1;
                    uint64_t base = (((uint64_t)(lctx*8)*64) + 0)*8;
                    MTREE(lit_counts, base, 3, bcode, bits_lit);
                    if (bcode == 4) benc_raw_bits(&ce, nib, 4);
                    prev2=prev1; prev1=bcode; prev_mm=0;
                }
                rp++; seq_t++; ref_t++; col++;
            } else if (op == 1) { // I
                uint32_t seq_pos_orig = s->strand ? (s->off + s->len - 1 - seq_t) : (s->off + seq_t);
                uint8_t nib = get_nib(seq_pos_orig);
                uint32_t bcode = nib_code(nib);
                if (s->strand && bcode < 4) bcode = 3 - bcode;
                int refbase = (rp < (int64_t)ref_len) ? base_code(ref[rp]) : 4;
                uint32_t rbm1 = (rp>0)?base_code(ref[rp-1]):4;
                uint32_t rbp1 = (rp+1<(int64_t)ref_len)?base_code(ref[rp+1]):4;
                int refk3 = (rbm1<4 && refbase<4 && rbp1<4) ? (int)((rbm1*4+refbase)*4+rbp1) : 64;
                uint32_t lctx = prev2*5+prev1;
                uint64_t base = (((uint64_t)(lctx*8)*64) + (uint64_t)(refk3<64?refk3:0))*8;
                MTREE(lit_counts, base, 3, bcode, bits_lit);
                if (bcode == 4) benc_raw_bits(&ce, nib, 4);
                prev2=prev1; prev1=bcode; ic++;
                seq_t++; col++;
            } else { // D
                dc++; rp++; ref_t++; prev_indel=1; col++;
            }
            prev_op = op;
        }
        if (si==0) fprintf(stderr, "seg0 mat %llu mm %llu\n", (unsigned long long)dbg_mat, (unsigned long long)dbg_mm);
    }
    benc_finish(&ce);
    free(recip); free(ev_counts); free(match_counts); free(mm_counts); free(lit_counts); free(mm2_counts);
    double total_bits = bits_ev + bits_mmflag + bits_mmtree + bits_lit;
    printf("mcols %llu mm %llu ins %llu del %llu\n", (unsigned long long)mcols, (unsigned long long)mmc, (unsigned long long)ic, (unsigned long long)dc);
    printf("minlen %u segs %d lit_bases %u lit_z %zu meta_raw %zu meta_z %zu range_bytes %zu (ev %.0f mmflag %.0f mmtree %.0f lit %.0f) TOTAL %zu\n",
        minlen, nseg, lit_count, lz, meta.len, mz, rc.len, bits_ev/8, bits_mmflag/8, bits_mmtree/8, bits_lit/8,
        lz + mz + rc.len);
    return 0;
}
