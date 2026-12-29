// Exact BEDZ v2 cost simulator for GIAB BED5, with model experiment hooks.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "cost_tab.h"

#define COUNT_LIMIT 1024
#define MAX_CTX 1<<20

static uint32_t recip_tab[COUNT_LIMIT+8];
static void init_recip(void){
    for(int i=0;i<COUNT_LIMIT+4;i++) recip_tab[i] = (uint32_t)((1u<<24)/(2u*(uint32_t)i+2u));
}
static inline uint32_t model_prob(const uint32_t *counts, uint64_t idx){
    uint32_t c = counts[idx];
    uint32_t n0 = c & 0xFFFFu, n1 = c >> 16;
    uint32_t n = n0 + n1;
    uint32_t p1 = (uint32_t)((((uint64_t)(2u*n1+1u)) * recip_tab[n]) >> 12);
    int p0 = 4096 - (int)p1;
    if(p0 < 1) p0 = 1; else if(p0 > 4095) p0 = 4095;
    return (uint32_t)p0;
}
static inline void model_update(uint32_t *counts, uint64_t idx, int bit){
    uint32_t c = counts[idx];
    uint32_t n0 = c & 0xFFFFu, n1 = c >> 16;
    uint32_t a = n0 + (bit==0), b = n1 + (bit==1);
    if(a + b >= COUNT_LIMIT) counts[idx] = ((a+1)>>1) | (((b+1)>>1)<<16);
    else counts[idx] = a | (b<<16);
}
typedef struct { uint32_t nbits; uint32_t *counts; } Tree;
typedef struct { uint32_t *counts; } Bits;
static uint64_t g_cost = 0;
static uint64_t g_cat_cost[16];
static int g_cat = 0;
static inline void enc_bit_raw(uint32_t prob, int bit){
    uint32_t pr = bit==0 ? prob : 4096-prob;
    g_cost += COST_TAB[pr];
    g_cat_cost[g_cat] += COST_TAB[pr];
}
static inline void tree_enc(Tree *t, uint64_t ctx, uint32_t sym){
    uint64_t base = ctx << t->nbits;
    uint64_t mm = 1;
    for(int i=(int)t->nbits-1;i>=0;i--){
        int bit = (sym >> i) & 1;
        uint64_t idx = base + mm;
        uint32_t p = model_prob(t->counts, idx);
        enc_bit_raw(p, bit);
        model_update(t->counts, idx, bit);
        mm = (mm<<1) | (uint64_t)bit;
    }
}
static inline void bit_enc(Bits *m, uint64_t ctx, int bit){
    uint32_t p = model_prob(m->counts, ctx);
    enc_bit_raw(p, bit);
    model_update(m->counts, ctx, bit);
}
static Tree tree_new(uint64_t nctx, uint32_t nbits){
    Tree t; t.nbits=nbits; t.counts = (uint32_t*)calloc(nctx*(1ull<<nbits), sizeof(uint32_t)); return t;
}
static Bits bits_new(uint64_t nctx){
    Bits b; b.counts = (uint32_t*)calloc(nctx, sizeof(uint32_t)); return b;
}

static inline uint64_t zigzag(int64_t v){ return ((uint64_t)(v<<1)) ^ ((uint64_t)(v>>63)); }
static inline int64_t unzigzag(uint64_t u){ return (int64_t)(u>>1) ^ -(int64_t)(u&1); }
static inline uint32_t bit_length(uint64_t u){ uint32_t b=0; while(u){ b++; u>>=1; } return b; }
static inline uint32_t min_u(uint32_t a, uint32_t b){ return a<b?a:b; }
static inline uint64_t min_u64(uint64_t a, uint64_t b){ return a<b?a:b; }
static inline uint32_t dna_code(unsigned char b){
    if(b=='A') return 0; if(b=='C') return 1; if(b=='G') return 2; if(b=='T') return 3; return 4;
}
static inline uint64_t extra_ctx(uint32_t bucket, uint32_t i, uint64_t pref, uint32_t mode, uint64_t state){
    if(mode==1){
        uint64_t pctx = i<=4 ? pref : (pref & 15);
        return (((uint64_t)min_u(bucket,31)*32 + min_u(i,31))*16 + pctx)*4 + state;
    } else if(mode==2){
        return ((uint64_t)min_u(bucket,31)*32 + min_u(i,31))*8 + state;
    }
    return (uint64_t)min_u(bucket,31)*32 + min_u(i,31);
}
static void enc_extra(Bits *m, uint32_t bucket, uint64_t u, uint32_t mode, uint64_t state){
    if(bucket>=2){
        uint64_t extra = u - (1ull << (bucket-1));
        uint32_t eb = bucket-1;
        uint64_t pref = 0;
        for(uint32_t i=0;i<eb;i++){
            int bit = (int)((extra >> (eb-1-i)) & 1);
            uint64_t ctx = extra_ctx(bucket, i, pref, mode, state);
            bit_enc(m, ctx, bit);
            pref = (pref<<1) | (uint64_t)bit;
        }
    }
}

// data
static int64_t *starts, *ends;
static int32_t *rlens, *alens;
static uint32_t *cid;
static unsigned char *refbuf, *altbuf;
static uint32_t *refoff, *altoff;
static int64_t nlines;
static int nchrom = 0;
static char chrom_names[64][64];

static int chrom_id(const char *s){
    for(int i=0;i<nchrom;i++) if(strcmp(chrom_names[i], s)==0) return i;
    strcpy(chrom_names[nchrom], s); return nchrom++;
}

static void load(const char *path){
    FILE *f = fopen(path, "r");
    if(!f){ perror("open"); exit(1); }
    size_t cap_lines = 6000000;
    starts = malloc(cap_lines*sizeof(int64_t)); ends = malloc(cap_lines*sizeof(int64_t));
    rlens = malloc(cap_lines*sizeof(int32_t)); alens = malloc(cap_lines*sizeof(int32_t));
    cid = malloc(cap_lines*sizeof(uint32_t));
    size_t capbuf = 32*1024*1024;
    refbuf = malloc(capbuf); altbuf = malloc(capbuf);
    refoff = malloc(cap_lines*sizeof(uint32_t)); altoff = malloc(cap_lines*sizeof(uint32_t));
    size_t rp=0, ap=0; nlines=0;
    char *line = malloc(1<<20);
    while(fgets(line, 1<<20, f)){
        char *p0=line;
        char *t1=strchr(p0,'\t'); if(!t1) continue;
        *t1=0; char *p1=t1+1;
        char *t2=strchr(p1,'\t'); *t2=0; char *p2=t2+1;
        char *t3=strchr(p2,'\t'); *t3=0; char *p3=t3+1;
        char *t4=strchr(p3,'\t'); *t4=0; char *p4=t4+1;
        char *nl=strchr(p4,'\n'); if(nl) *nl=0;
        if(rp > capbuf-1024 || ap > capbuf-1024){ fprintf(stderr,"buf overflow\n"); exit(1); }
        if(nlines >= (int64_t)cap_lines){ fprintf(stderr,"line overflow\n"); exit(1); }
        starts[nlines] = atoll(p1); ends[nlines] = atoll(p2);
        cid[nlines] = chrom_id(p0);
        rlens[nlines] = strlen(p3); alens[nlines] = strlen(p4);
        refoff[nlines] = rp; memcpy(refbuf+rp, p3, rlens[nlines]+1); rp += rlens[nlines]+1;
        altoff[nlines] = ap; memcpy(altbuf+ap, p4, alens[nlines]+1); ap += alens[nlines]+1;
        nlines++;
    }
    free(line); fclose(f);
    fprintf(stderr, "loaded %lld lines, %d chroms, refbuf %zu altbuf %zu\n", (long long)nlines, nchrom, rp, ap);
}

// start cost estimate (matching v2 est_start_cost)
static uint64_t bit_cost_hist(uint64_t c0, uint64_t c1){
    uint64_t t=c0+c1; if(!t) return 0;
    uint32_t p0 = (uint32_t)((c0*4096)/t);
    uint32_t pp = p0<1?1:(p0>4095?4095:p0);
    return (uint64_t)COST_TAB[pp]*c0 + (uint64_t)COST_TAB[4096-pp]*c1;
}
static uint64_t tree_cost_hist(const uint64_t *hist, uint32_t nbits){
    uint64_t cost=0;
    for(uint32_t d=0; d<nbits; d++){
        uint64_t npref = 1ull<<d;
        uint64_t half = 1ull<<(nbits-1-d);
        for(uint64_t p=0;p<npref;p++){
            uint64_t base0 = (p<<1)*half, base1 = base0+half;
            uint64_t c0=0,c1=0;
            for(uint64_t k=0;k<half;k++){ c0 += hist[base0+k]; c1 += hist[base1+k]; }
            cost += bit_cost_hist(c0,c1);
        }
    }
    return cost;
}
static uint64_t est_start_cost(const uint64_t *bkt, const uint64_t *b0, const uint64_t *b1){
    uint64_t cost = tree_cost_hist(bkt, 6);
    for(int i=0;i<1024;i++) cost += bit_cost_hist(b0[i], b1[i]);
    return cost;
}

int main(int argc, char **argv){
    init_recip();
    const char *path = argc>1 ? argv[1] : "corpora/wave4/bed/giab_hg001_happy.bed";
    const char *variant = argc>2 ? argv[2] : "v2";
    load(path);
    // verify end == start + reflen
    long long bad=0;
    for(int64_t i=0;i<nlines;i++) if(ends[i] != starts[i]+rlens[i]) bad++;
    fprintf(stderr, "end != start+reflen: %lld\n", bad);
    // start mode estimate (v2)
    uint64_t d_bkt[64]={0}, g_bkt[64]={0}, d_b0[1024]={0}, d_b1[1024]={0}, g_b0[1024]={0}, g_b1[1024]={0};
    int64_t prev_start_f=0, prev_end_f=0; uint32_t prev_cid=0xFFFFFFFF;
    for(int64_t i=0;i<nlines;i++){
        uint32_t ch = (i==0 || cid[i]!=prev_cid) ? 1 : 0;
        int64_t delta_f = ch ? starts[i] : starts[i]-prev_start_f;
        int64_t gap_f = ch ? starts[i] : starts[i]-prev_end_f;
        uint64_t du = zigzag(delta_f); uint32_t db = bit_length(du);
        if(db<64){ d_bkt[db]++; if(db>=2){ uint64_t ex=du-(1ull<<(db-1)); uint32_t eb=db-1; for(uint32_t k=0;k<eb;k++){ int bit=(ex>>(eb-1-k))&1; uint64_t idx=(uint64_t)min_u(db,31)*32+min_u(k,31); if(bit) d_b1[idx]++; else d_b0[idx]++; } } }
        uint64_t gu = zigzag(gap_f); uint32_t gb = bit_length(gu);
        if(gb<64){ g_bkt[gb]++; if(gb>=2){ uint64_t ex=gu-(1ull<<(gb-1)); uint32_t eb=gb-1; for(uint32_t k=0;k<eb;k++){ int bit=(ex>>(eb-1-k))&1; uint64_t idx=(uint64_t)min_u(gb,31)*32+min_u(k,31); if(bit) g_b1[idx]++; else g_b0[idx]++; } } }
        prev_cid = cid[i]; prev_start_f = starts[i]; prev_end_f = ends[i];
    }
    uint64_t est_delta = est_start_cost(d_bkt,d_b0,d_b1);
    uint64_t est_gap = est_start_cost(g_bkt,g_b0,g_b1);
    int start_mode = (est_gap < est_delta) ? 1 : 0;
    fprintf(stderr, "est_delta=%llu est_gap=%llu -> mode=%s\n", (unsigned long long)est_delta, (unsigned long long)est_gap, start_mode?"GAP":"DELTA");

    // init models
    Tree chrom_tree = tree_new(64, 5);
    Bits chrom_same = bits_new(1);
    Tree start_bkt = tree_new(16384, 6);
    Bits start_extra = bits_new(65536);
    Tree dna_bkt = tree_new(64, 6);
    Bits dna_extra = bits_new(1024);
    Tree dna_base = tree_new(186624, 3);
    Tree alt_bkt = tree_new(256, 6);
    Bits alt_extra = bits_new(1024);
    Tree alt_base = tree_new(256, 3);
    Tree alt_p = tree_new(24, 5);
    Tree alt_s = tree_new(24, 5);
    Bits line_reg = bits_new(1);

    // col state (start and dna length state)
    uint32_t c0_prev = 0xFFFFFFFF;
    uint32_t st_prev_bucket=0, st_ema=0, st_hist0=0, st_hist1=0, st_hist2=0, st_hist3=0, st_hist_n=0;
    int64_t st_prev_pos=0;
    uint32_t st_prev_len_bucket=0, st_prev2_len_bucket=0; // cols[1].prev_len_bucket etc
    uint32_t dna_prev_len_bucket=0, dna_prev2_len_bucket=0;
    uint32_t alt_prev_len_bucket=0, alt_prev2_len_bucket=0;
    uint32_t end_prev_bucket=0, end_prev2_bucket=0;
    uint32_t alt_prev_val=0, alt_prev2=0;
    uint32_t last_ref=0, last_alt=0;
    int64_t prev_end=0;
    uint64_t cat_col[8]={0};
    // extra instrumentation: bucket vs extra bits for start and dna
    uint64_t start_bkt_cost=0, start_ex_cost=0;
    uint64_t ref_len_cost=0, ref_base_cost=0, alt_len_cost=0, alt_snp_cost=0, alt_ps_cost=0, alt_mid_cost=0;

    for(int64_t li=0; li<nlines; li++){
        g_cat = 0;
        bit_enc(&line_reg, 0, 1);
        // chrom
        g_cat = 1;
        uint32_t cidv = cid[li];
        int same = (c0_prev != 0xFFFFFFFF && cidv == c0_prev);
        uint32_t changed = same ? 0 : 1;
        bit_enc(&chrom_same, 0, same?1:0);
        if(!same) tree_enc(&chrom_tree, min_u(c0_prev,63), cidv);
        c0_prev = cidv;
        // col3 DNA ref
        g_cat = 2;
        const unsigned char *rv = refbuf + refoff[li];
        const unsigned char *av = altbuf + altoff[li];
        uint32_t rl = rlens[li], al = alens[li];
        {
            uint64_t u = zigzag(rl);
            uint32_t bucket = bit_length(u);
            uint64_t ctx = (uint64_t)min_u(dna_prev_len_bucket,7)*8 + min_u(dna_prev2_len_bucket,7);
            uint64_t before = g_cost;
            tree_enc(&dna_bkt, ctx, bucket);
            uint32_t state = min_u(dna_prev_len_bucket,3);
            enc_extra(&dna_extra, bucket, u, 0, state);
            ref_len_cost += g_cost-before;
            before = g_cost;
            dna_prev2_len_bucket = dna_prev_len_bucket;
            dna_prev_len_bucket = bucket;
            uint32_t prevb=5, prev2b=5, prev3b=5, prev4b=5, firstb=5;
            uint64_t lb = min_u(rl,7);
            for(uint32_t i=0;i<rl;i++){
                uint32_t code = dna_code(rv[i]);
                uint64_t idxc = (i==0)?0:((i==1)?1:2);
                uint32_t fb = (i>0)?firstb:5;
                uint64_t ctxb = ((((((uint64_t)prevb*6+prev2b)*6+prev3b)*6+prev4b)*6+fb)*3+idxc)*8+lb;
                tree_enc(&dna_base, ctxb, code);
                if(i==0) firstb=code;
                prev4b=prev3b; prev3b=prev2b; prev2b=prevb; prevb=code;
            }
            ref_base_cost += g_cost-before;
        }
        // col1 START
        g_cat = 3;
        {
            int64_t v = starts[li];
            int64_t raw_v = changed ? v : (start_mode==1 ? v - prev_end : v - st_prev_pos);
            uint64_t u = zigzag(raw_v);
            uint32_t bucket = bit_length(u);
            uint32_t currl = min_u(dna_prev_len_bucket,7); // current ref len bucket (updated)
            uint32_t pb = min_u(st_prev_bucket,7);
            uint32_t em = min_u(st_ema,15);
            uint32_t plb = min_u(st_prev_len_bucket,7);
            uint64_t ctx = (((uint64_t)pb*16+em)*8+plb)*8+currl;
            ctx = ctx*2 + changed;
            uint64_t c0 = g_cat_cost[g_cat];
            tree_enc(&start_bkt, ctx, bucket);
            uint64_t c1 = g_cat_cost[g_cat];
            uint32_t state = min_u(st_prev_len_bucket,7);
            enc_extra(&start_extra, bucket, u, 2, state);
            uint64_t c2 = g_cat_cost[g_cat];
            start_bkt_cost += c1-c0; start_ex_cost += c2-c1;
            st_prev_bucket = bucket;
            st_ema = (st_ema*3 + bucket)/4;
            st_hist0=st_hist1; st_hist1=st_hist2; st_hist2=st_hist3; st_hist3=bucket;
            if(st_hist_n<4) st_hist_n++;
            st_prev_pos = v;
            end_prev2_bucket = end_prev_bucket;
            end_prev_bucket = bucket;
        }
        // col4 DNA_ALT
        g_cat = 4;
        {
            uint64_t u = zigzag(al);
            uint32_t bucket = bit_length(u);
            uint64_t ctx = (((uint64_t)min_u(alt_prev_len_bucket,7)*8 + min_u(alt_prev2_len_bucket,7))*2 + changed)*2 + (rl==1?1:0);
            uint64_t before = g_cost;
            tree_enc(&alt_bkt, ctx, bucket);
            uint32_t state = min_u(alt_prev_len_bucket,3);
            enc_extra(&alt_extra, bucket, u, 0, state);
            alt_len_cost += g_cost-before;
            alt_prev2_len_bucket = alt_prev_len_bucket;
            alt_prev_len_bucket = bucket;
            if(rl==1 && al==1){
                before = g_cost;
                uint32_t ref_code = dna_code(rv[0]);
                uint32_t alt_code = dna_code(av[0]);
                uint64_t ctxb = (uint64_t)ref_code*25 + (uint64_t)last_ref*5 + last_alt;
                tree_enc(&alt_base, ctxb, alt_code);
                alt_snp_cost += g_cost-before;
            } else {
                before = g_cost;
                uint32_t p=0; uint32_t mn = rl<al?rl:al;
                while(p<mn && rv[p]==av[p]) p++;
                uint32_t sl=0; uint32_t nr=rl-p, na=al-p; uint32_t mn2 = nr<na?nr:na;
                while(sl<mn2 && rv[rl-1-sl]==av[al-1-sl]) sl++;
                uint64_t typ = (rl>1 && al==1)?0:((rl==1 && al>1)?1:2);
                uint64_t pctx = typ*8 + min_u(alt_prev_val,7);
                if(p<31) tree_enc(&alt_p, pctx, p);
                else { tree_enc(&alt_p, pctx, 31); }
                uint64_t sctx = typ*8 + min_u(alt_prev2,7);
                if(sl<31) tree_enc(&alt_s, sctx, sl);
                else { tree_enc(&alt_s, sctx, 31); }
                alt_ps_cost += g_cost-before;
                before = g_cost;
                alt_prev_val = p; alt_prev2 = sl;
                uint32_t mid_len = al - p - sl;
                uint32_t anchor = p>0 ? dna_code(rv[p-1]) : 5;
                uint32_t prevb = anchor;
                for(uint32_t i=0;i<mid_len;i++){
                    uint32_t code = dna_code(av[p+i]);
                    uint64_t isf = (i==0)?1:0;
                    uint64_t ctxb = 125 + (((uint64_t)prevb*6 + anchor)*2 + isf);
                    tree_enc(&alt_base, ctxb, code);
                    prevb = code;
                }
                alt_mid_cost += g_cost-before;
            }
            last_ref = dna_code(rv[rl-1]);
            last_alt = dna_code(av[al-1]);
        }
        // end line
        int64_t len_v = ends[li] - starts[li];
        uint32_t lb = bit_length(zigzag(len_v));
        st_prev2_len_bucket = st_prev_len_bucket;
        st_prev_len_bucket = lb;
        prev_end = ends[li];
    }
    double total_bits = (double)g_cost/256.0;
    printf("variant=%s total=%.1f bits = %.0f bytes\n", variant, total_bits, total_bits/8.0);
    printf("  chrom=%.1f bits (%.0f B) ref=%.1f (%.0f B) start=%.1f (%.0f B) alt=%.1f (%.0f B)\n",
        (double)g_cat_cost[1]/256.0, (double)g_cat_cost[1]/256.0/8.0,
        (double)g_cat_cost[2]/256.0, (double)g_cat_cost[2]/256.0/8.0,
        (double)g_cat_cost[3]/256.0, (double)g_cat_cost[3]/256.0/8.0,
        (double)g_cat_cost[4]/256.0, (double)g_cat_cost[4]/256.0/8.0);
    printf("  start: bucket=%.1f bits (%.0f B), extra=%.1f bits (%.0f B)\n",
        (double)start_bkt_cost/256.0, (double)start_bkt_cost/256.0/8.0,
        (double)start_ex_cost/256.0, (double)start_ex_cost/256.0/8.0);
    printf("  ref: len=%.1f bits (%.0f B), base=%.1f bits (%.0f B)\n",
        (double)ref_len_cost/256.0, (double)ref_len_cost/256.0/8.0,
        (double)ref_base_cost/256.0, (double)ref_base_cost/256.0/8.0);
    printf("  alt: len=%.1f bits (%.0f B), snp=%.1f bits (%.0f B), ps=%.1f bits (%.0f B), mid=%.1f bits (%.0f B)\n",
        (double)alt_len_cost/256.0, (double)alt_len_cost/256.0/8.0,
        (double)alt_snp_cost/256.0, (double)alt_snp_cost/256.0/8.0,
        (double)alt_ps_cost/256.0, (double)alt_ps_cost/256.0/8.0,
        (double)alt_mid_cost/256.0, (double)alt_mid_cost/256.0/8.0);
    return 0;
}
