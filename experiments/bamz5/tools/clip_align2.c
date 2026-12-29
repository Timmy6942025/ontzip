// Gapped soft-clip reference aligner prototype: measure aligned coverage + estimate encoded bytes
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <zlib.h>
#include "bamz2_common.h"
#include "bamz2_bam.h"

static uint8_t *bam; static size_t bam_len;
static RefData ref; static Fasta fa;
static uint8_t *load_bam(const char *path, size_t *len) {
    gzFile f = gzopen(path, "rb"); if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(1); }
    size_t cap = 1 << 28, n = 0; uint8_t *b = (uint8_t*)malloc(cap);
    for (;;) { if (n == cap) { cap *= 2; b = (uint8_t*)realloc(b, cap); } int r = gzread(f, b + n, (unsigned)(cap - n > (1u << 30) ? (1u << 30) : cap - n)); if (r <= 0) break; n += r; }
    gzclose(f); *len = n; return b;
}
static void build_ref(const uint8_t *bam, size_t bam_len, const char *fasta_path) {
    memset(&ref, 0, sizeof(ref));
    if (!b2_load_fasta(fasta_path, &fa)) { fprintf(stderr, "bad fasta\n"); exit(1); }
    ref.seq = fa.seq; ref.seq_len = fa.seq_len; ref.seq_off = fa.seq_off; ref.seq_len_arr = fa.seq_len_arr; ref.n_ref = fa.n;
    uint64_t h = b2_xxh64(fa.seq, fa.seq_len); for (uint32_t i = 0; i < fa.n; i++) h = b2_mix64(h ^ fa.seq_len_arr[i]); ref.hash = h;
    uint32_t l_text = rd_u32(bam, 4); size_t off = 8 + l_text; uint32_t n_ref = rd_u32(bam, off); off += 4;
    ref.ref_map = (uint16_t*)malloc(2 * (n_ref + 1)); ref.n_map = n_ref;
    for (uint32_t i = 0; i < n_ref; i++) {
        uint32_t ln = rd_u32(bam, off); off += 4; char nm[256]; uint32_t cl = ln > 255 ? 255 : ln; memcpy(nm, bam + off, cl); nm[cl] = 0; off += ln + 4;
        ref.ref_map[i] = 0xFFFF; for (uint32_t j = 0; j < fa.n; j++) if (strcmp(nm, fa.names[j]) == 0) { ref.ref_map[i] = (uint16_t)j; break; }
    }
}
static uint64_t gd_name_hash(const uint8_t *p, uint32_t n) { uint64_t h = 1469598103934665603ULL; for (uint32_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; } return h; }
static inline uint8_t b2_comp_nib2(uint8_t n) { return (uint8_t)(((n & 1) << 3) | ((n & 2) << 1) | ((n & 4) >> 1) | ((n & 8) >> 3)); }
typedef struct { uint32_t rec, prim, off; uint8_t flags; } DedupEnt;
static int compute_global_dedup2(const uint8_t *raw, const Rec *recs, int n_recs, const uint32_t *cigs, DedupEnt **out, int *n_out) {
    int cap = 1; while (cap < n_recs * 2 + 4) cap <<= 1; int *ht = (int*)malloc(sizeof(int) * (size_t)cap); for (int i = 0; i < cap; i++) ht[i] = -1;
    for (int i = 0; i < n_recs; i++) { const Rec *r = &recs[i]; if ((r->flag & 0x900) || r->l_seq == 0) continue; const uint8_t *nm = raw + r->name_off; uint32_t nl = r->name_len; uint32_t slot = (uint32_t)(gd_name_hash(nm, nl) & (uint64_t)(cap - 1)); for (;;) { int e = ht[slot]; if (e < 0) { ht[slot] = i; break; } const Rec *er = &recs[e]; if (er->name_len == nl && memcmp(raw + er->name_off, nm, nl) == 0) break; slot = (slot + 1) & (uint32_t)(cap - 1); } }
    DedupEnt *plan = NULL; int n = 0, capn = 0;
    for (int i = 0; i < n_recs; i++) {
        const Rec *r = &recs[i]; if (!(r->flag & 0x900) || r->l_seq == 0) continue; const uint8_t *nm = raw + r->name_off; uint32_t nl = r->name_len;
        uint32_t slot = (uint32_t)(gd_name_hash(nm, nl) & (uint64_t)(cap - 1)); int p = -1;
        for (;;) { int e = ht[slot]; if (e < 0) break; const Rec *er = &recs[e]; if (er->name_len == nl && memcmp(raw + er->name_off, nm, nl) == 0) { p = e; break; } slot = (slot + 1) & (uint32_t)(cap - 1); }
        if (p < 0 || p == i) continue; const Rec *pr = &recs[p]; uint32_t Lp = pr->l_seq, Ls = r->l_seq; if (Ls > Lp) continue;
        uint32_t h = 0; for (int j = 0; j < r->n_cig; j++) { uint32_t c = cigs[r->cig_off + j]; if ((c & 15) == 5) h += c >> 4; else break; }
        if (h > Lp || Ls > Lp - h) continue; if (Ls & 1) { uint8_t last = raw[r->seq_off + (Ls - 1) / 2]; if ((last & 15) != 0) continue; }
        int rc = ((r->flag & 16) != 0) != ((pr->flag & 16) != 0); uint32_t off = rc ? (Lp - h - Ls) : h; int ok = 1;
        for (uint32_t t = 0; t < Ls && ok; t++) { uint8_t ni = (t & 1) ? (raw[r->seq_off + (t >> 1)] & 15) : (raw[r->seq_off + (t >> 1)] >> 4); uint32_t pt = rc ? (off + Ls - 1 - t) : (off + t); uint8_t np = (pt & 1) ? (raw[pr->seq_off + (pt >> 1)] & 15) : (raw[pr->seq_off + (pt >> 1)] >> 4); if (rc) np = b2_comp_nib2(np); if (ni != np) ok = 0; }
        if (!ok) continue; if (n >= capn) { capn = capn ? capn * 2 : 64; plan = (DedupEnt*)realloc(plan, sizeof(DedupEnt) * (size_t)capn); } plan[n++] = (DedupEnt){(uint32_t)i, (uint32_t)p, off, 0};
    }
    free(ht); *out = plan; *n_out = n; return 0;
}

// full k=13 index: count sort
#define K 13
#define NKEY (1u << 26)
static uint32_t *kstart; // NKEY+1
static uint32_t *kpos;  // packed (contig<<28)|pos
static inline uint32_t kmer_code(const uint8_t *s, int i) {
    uint32_t v = 0;
    for (int j = 0; j < K; j++) { uint8_t b = b2_base_code(s[i + j]); if (b >= 4) return 0xFFFFFFFFu; v = (v << 2) | b; }
    return v;
}
static void build_index(void) {
    kstart = (uint32_t*)calloc((size_t)NKEY + 1, 4);
    uint64_t total = 0;
    for (uint32_t c = 0; c < ref.n_ref; c++) {
        const uint8_t *rs = ref.seq + ref.seq_off[c]; uint64_t L = ref.seq_len_arr[c];
        for (uint64_t i = 0; i + K <= L; i++) { uint32_t k = kmer_code(rs, (int)i); if (k != 0xFFFFFFFFu) { kstart[k + 1]++; total++; } }
    }
    for (uint32_t i = 1; i <= NKEY; i++) kstart[i] += kstart[i - 1];
    kpos = (uint32_t*)malloc(sizeof(uint32_t) * (size_t)total);
    uint32_t *cur = (uint32_t*)malloc(4 * (size_t)NKEY);
    memcpy(cur, kstart, 4 * (size_t)NKEY);
    for (uint32_t c = 0; c < ref.n_ref; c++) {
        const uint8_t *rs = ref.seq + ref.seq_off[c]; uint64_t L = ref.seq_len_arr[c];
        for (uint64_t i = 0; i + K <= L; i++) { uint32_t k = kmer_code(rs, (int)i); if (k != 0xFFFFFFFFu) kpos[cur[k]++] = (c << 28) | (uint32_t)i; }
    }
    free(cur);
    fprintf(stderr, "index built: %llu positions, %u kmers\n", (unsigned long long)total, NKEY);
}
static inline int ref_base_at(uint32_t c, uint32_t pos) {
    if (c >= ref.n_ref || pos >= ref.seq_len_arr[c]) return 4;
    return b2_base_code(ref.seq[ref.seq_off[c] + pos]);
}

// banded edit distance alignment of seq[0..n) to ref[rs..rs+n) with band B; returns stats and best subsegment
// Simple Levenshtein DP with traceback. Stores full banded matrix for n<=6000.
#define BAND 24
static int8_t *tb; static int tbm_cap = 0;
typedef struct { int ok; int s, e; int rstart, rend; int matches, mm, ins, del; int strand, contig; uint8_t *path; int path_n; } Seg;
static Seg align_banded(const uint8_t *seq, int n, int strand, uint32_t contig, int ref_start, int *out_mm, int *out_ins, int *out_del, int *out_match, int *out_rstart, int *out_rend) {
    Seg res; memset(&res, 0, sizeof(res));
    if (n <= 0) return res;
    const int W = 2 * BAND + 1;
    if (tbm_cap < n * W) { tbm_cap = n * W + 1024; tb = (int8_t*)realloc(tb, (size_t)tbm_cap); }
    int *prev = (int*)malloc(sizeof(int) * W), *cur = (int*)malloc(sizeof(int) * W);
    const int INF = 1000000;
    // j = diagonal offset d in [-BAND, BAND] where ref index = i + d (i is seq index 0..n)
    for (int d = -BAND; d <= BAND; d++) { prev[d + BAND] = (d >= 0) ? d : INF; } // i=0: ref prefix length d (ref positions consumed)
    // store traceback for i>=1: 0=diag(match/mm), 1=up(del in seq? ref gap), 2=left(ins in seq? seq gap)
    for (int i = 1; i <= n; i++) {
        for (int d = -BAND; d <= BAND; d++) {
            int j = i + d; int best = INF; int8_t dir = 0;
            // ref char at ref_start + j - 1 for diag and up
            if (d >= -BAND && j - 1 >= 0) {
                int rb = ref_base_at(contig, (uint32_t)(ref_start + j - 1));
                int sb = seq[i - 1];
                int cost = (rb == sb) ? 0 : 1;
                if (prev[d + BAND] < INF) { int v = prev[d + BAND] + cost; if (v < best) { best = v; dir = 0; } }
            }
            if (d + 1 <= BAND && prev[d + 1 + BAND] < INF) { int v = prev[d + 1 + BAND] + 1; if (v < best) { best = v; dir = 1; } } // consume ref only (deletion in seq / ref insertion)
            if (d - 1 >= -BAND && cur[d - 1 + BAND] < INF) { int v = cur[d - 1 + BAND] + 1; if (v < best) { best = v; dir = 2; } } // consume seq only (insertion in seq)
            cur[d + BAND] = best;
            tb[(size_t)(i - 1) * W + (d + BAND)] = dir;
        }
        int *tmp = prev; prev = cur; cur = tmp;
    }
    // choose end diagonal with minimum cost at i=n; require ref end within bounds
    int bestd = 0, bestv = INF;
    for (int d = -BAND; d <= BAND; d++) if (prev[d + BAND] < bestv) { bestv = prev[d + BAND]; bestd = d; }
    free(prev); free(cur);
    if (bestv >= INF) return res;
    // traceback
    int i = n, d = bestd;
    int mm = 0, ins = 0, del = 0, match = 0;
    // columns arrays: store per-seq-position op and ref advance
    // ops from end to start: 0 diag match, 1 diag mm, 2 del(ref only), 3 ins(seq only)
    // build path arrays size n+ (indels)
    int cap = 2 * n + 2 * BAND + 32; uint8_t *ops = (uint8_t*)malloc(cap); int *rp = (int*)malloc(sizeof(int) * cap); int np = 0;
    int j = n + d;
    while (i > 0 || j > 0) {
        if (i == 0) { // remaining ref prefix j: free? these are ref chars before start; shouldn't happen if j>0 means start offset; stop
            break;
        }
        int dir = tb[(size_t)(i - 1) * W + (d + BAND)];
        if (dir == 0) {
            int rb = ref_base_at(contig, (uint32_t)(ref_start + j - 1)); int sb = seq[i - 1];
            int ismatch = (rb == sb); if (ismatch) match++; else mm++;
            if (np >= cap) { cap *= 2; ops = (uint8_t*)realloc(ops, cap); rp = (int*)realloc(rp, sizeof(int) * cap); }
            ops[np] = ismatch ? 0 : 1; rp[np] = ref_start + j - 1; np++;
            i--; j--;
        } else if (dir == 1) { // from prev[d+1]: seq-only consumed -> insertion relative to ref
            if (np >= cap) { cap *= 2; ops = (uint8_t*)realloc(ops, cap); rp = (int*)realloc(rp, sizeof(int) * cap); }
            ops[np] = 3; rp[np] = ref_start + j; np++;
            ins++; i--; d = j - i;
        } else { // from cur[d-1]: ref-only consumed -> deletion relative to seq
            if (np >= cap) { cap *= 2; ops = (uint8_t*)realloc(ops, cap); rp = (int*)realloc(rp, sizeof(int) * cap); }
            ops[np] = 2; rp[np] = ref_start + j - 1; np++;
            del++; j--; d = j - i;
        }
    }
    // reverse ops (they were collected end->start); compute stats and best subsegment
    // Build forward columns: seq_pos and ref_pos for each op
    int m = np;
    // reverse arrays
    for (int a = 0, b = m - 1; a < b; a++, b--) { uint8_t t = ops[a]; ops[a] = ops[b]; ops[b] = t; int tr = rp[a]; rp[a] = rp[b]; rp[b] = tr; }
    // assign seq positions; find first full ref coord
    int ref0 = ref_start;
    if (m > 0) { /* ops[0] ref pos is rp[0] or rp[0] for del; just use rp for coords */ }
    // compute Kadane best segment over columns: match +1, mm -4, del/ins -4
    int best_s = 0, best_e = 0, best_score = 0; int cur_s = 0, cur_score = 0;
    // track seq index at each column
    int *sp = (int*)malloc(sizeof(int) * (m + 1)); int si = 0;
    for (int k = 0; k < m; k++) { sp[k] = si; if (ops[k] == 0 || ops[k] == 1 || ops[k] == 3) si++; }
    sp[m] = si;
    for (int k = 0; k < m; k++) {
        int w = (ops[k] == 0) ? 1 : -4;
        if (cur_score + w <= 0) { cur_score = 0; cur_s = k + 1; }
        else { cur_score += w; if (cur_score > best_score) { best_score = cur_score; best_s = cur_s; best_e = k + 1; } }
    }
    // compute stats in best segment
    int bm = 0, bmm = 0, bins = 0, bdel = 0, bref_s = 0, bref_e = 0; int have_ref = 0;
    for (int k = best_s; k < best_e; k++) {
        if (ops[k] == 0) { bm++; if (!have_ref) { bref_s = rp[k]; have_ref = 1; } bref_e = rp[k] + 1; }
        else if (ops[k] == 1) { bmm++; if (!have_ref) { bref_s = rp[k]; have_ref = 1; } bref_e = rp[k] + 1; }
        else if (ops[k] == 2) { bdel++; if (!have_ref) { bref_s = rp[k]; have_ref = 1; } bref_e = rp[k] + 1; }
        else { bins++; }
    }
    int seq_s = sp[best_s], seq_e = sp[best_e];
    res.ok = (best_e > best_s && have_ref);
    res.s = seq_s; res.e = seq_e; res.rstart = bref_s; res.rend = bref_e;
    res.matches = bm; res.mm = bmm; res.ins = bins; res.del = bdel; res.strand = strand; res.contig = contig;
    if (res.ok) {
        int pn = best_e - best_s;
        res.path = (uint8_t*)malloc((size_t)pn + 1);
        res.path_n = pn;
        for (int k = 0; k < pn; k++) { uint8_t o = ops[best_s + k]; res.path[k] = (o == 0 || o == 1) ? 0 : (o == 2 ? 2 : 1); }
    } else { res.path = NULL; res.path_n = 0; }
    free(ops); free(rp); free(sp);
    return res;
}

typedef struct { int strand; int d; uint32_t contig; int count; } Diag;
static int diag_find(Diag *arr, int n, int strand, int d, uint32_t contig) {
    for (int i = 0; i < n; i++) if (arr[i].strand == strand && arr[i].d == d && arr[i].contig == contig) return i;
    return -1;
}


int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s bam ref [max_recs]\n", argv[0]); return 1; }
    int max_recs = argc > 3 ? atoi(argv[3]) : 1000000000;
    bam = load_bam(argv[1], &bam_len); build_ref(bam, bam_len, argv[2]);
    uint64_t hdr_len = b2_bam_header_len(bam, bam_len);
    Rec *recs = NULL; uint32_t *cigs = NULL; uint32_t ncig = 0; int nrecs = b2_parse_records(bam, bam_len, hdr_len, &recs, &cigs, &ncig);
    DedupEnt *gplan = NULL; int n_gplan = 0; compute_global_dedup2(bam, recs, nrecs, cigs, &gplan, &n_gplan);
    uint8_t *is_dedup = (uint8_t*)calloc(nrecs + 1, 1); for (int j = 0; j < n_gplan; j++) is_dedup[gplan[j].rec] = 1;
    build_index();
    uint64_t clip_bases = 0, aligned_bases = 0, match_bases = 0, mm_bases = 0, ins_bases = 0, del_bases = 0, segs = 0, runs = 0, runs_aligned = 0, lit_bases = 0;
    uint64_t seg_meta_bytes = 0;
    double ident_sum = 0;
    uint8_t *run = (uint8_t*)malloc(1 << 20);
    FILE *dumpf = NULL; { const char *dp = getenv("SEGDUMP"); if (dp) dumpf = fopen(dp, "wb"); }
    uint64_t clip_global = 0;
    uint64_t run_len_hist[8] = {0}, run_cnt_hist[8] = {0}, seg_len_hist[8] = {0}, seg_cnt_hist[8] = {0};
    int dbg_runs = 0;
    for (int i = 0; i < nrecs && i < max_recs; i++) {
        if (is_dedup[i]) continue;
        const Rec *r = &recs[i]; uint32_t L = r->l_seq; if (L == 0) continue; uint32_t sp = 0;
        for (int j = 0; j < r->n_cig; j++) {
            uint32_t c = cigs[r->cig_off + j]; uint32_t op = c & 15, len = c >> 4;
            if (op == 4) {
                uint32_t rl = 0;
                for (uint32_t k = 0; k < len && sp < L; k++, sp++) {
                    uint8_t nib = (sp & 1) ? (bam[r->seq_off + (sp >> 1)] & 15) : (bam[r->seq_off + (sp >> 1)] >> 4);
                    run[rl++] = b2_nib_code(nib);
                }
                if (rl == 0) continue;
                runs++; clip_bases += rl;
                int hitseeds = 0, totseeds = 0;
                if (0 && rl > 300) {
                    for (uint32_t tt = 0; tt + K <= rl; tt += 16) {
                        for (int stt = 0; stt < 2; stt++) {
                            uint32_t vv = 0; int ok2 = 1;
                            for (int qq = 0; qq < K; qq++) { uint8_t bb = stt ? (3 - run[tt + K - 1 - qq]) : run[tt + qq]; if (bb >= 4) { ok2 = 0; break; } vv = (vv << 2) | bb; }
                            if (!ok2) continue; totseeds++;
                            if (kstart[vv+1] > kstart[vv]) hitseeds++;
                        }
                    }
                    fprintf(stderr, "RUN rec %d len %u seedhits %d/%d\n", i, rl, hitseeds, totseeds);
                }
                { int b = rl < 32 ? 0 : rl < 64 ? 1 : rl < 128 ? 2 : rl < 256 ? 3 : rl < 512 ? 4 : rl < 1024 ? 5 : rl < 4096 ? 6 : 7; run_len_hist[b] += rl; run_cnt_hist[b]++; }
                // recursive segmentation stack
                int stack[128][2]; int sp_top = 0; stack[sp_top][0] = 0; stack[sp_top][1] = (int)rl; sp_top++;
                int any_aligned = 0;
                while (sp_top > 0) {
                    sp_top--; int lo = stack[sp_top][0], hi = stack[sp_top][1];
                    int n = hi - lo;
                    if (n < 16) { lit_bases += n; continue; }
                    // collect diagonal candidates from seeds in [lo,hi)
                    enum { DCAP = 8192 };
                    static uint64_t dkey[DCAP]; static int dcount[DCAP]; static int dslot[DCAP];
                    for (int q = 0; q < DCAP; q++) dkey[q] = ~0ULL;
                    int nc = 0;
                    for (int strand = 0; strand < 2; strand++) {
                        for (int t = lo; t + K <= hi; t += 8) {
                            uint32_t v = 0; int ok = 1;
                            for (int q = 0; q < K; q++) { uint8_t b = strand ? (3 - run[t + K - 1 - q]) : run[t + q]; if (b >= 4) { ok = 0; break; } v = (v << 2) | b; }
                            if (!ok) continue;
                            uint32_t st = kstart[v], en = kstart[v + 1]; uint32_t occ = en - st;
                            if (occ == 0 || occ > 256) continue;
                            int rcp = strand ? (int)(rl - t - K) : t;
                            uint32_t step = occ > 16 ? occ / 16 : 1;
                            for (uint32_t q = 0; q < occ; q += step) {
                                uint32_t pk = kpos[st + q]; uint32_t cg = pk >> 28; uint32_t rp = pk & 0x0FFFFFFF;
                                int d = (int)rp - rcp;
                                uint64_t key = ((uint64_t)strand << 63) | ((uint64_t)cg << 40) | (uint32_t)d;
                                uint32_t h = (uint32_t)((key * 11400714819323198485ULL) >> 51) & (DCAP - 1);
                                for (int pr = 0; pr < 32; pr++) {
                                    if (dkey[h] == key) { dcount[h]++; break; }
                                    if (dkey[h] == ~0ULL) { dkey[h] = key; dcount[h] = 1; dslot[nc++] = (int)h; break; }
                                    h = (h + 1) & (DCAP - 1);
                                }
                            }
                        }
                    }
                    // pick top 4 diagonals by count
                    Seg bestseg; memset(&bestseg, 0, sizeof(bestseg));
                    int bestscore = 0;
                    for (int pass = 0; pass < 4 && nc > 0; pass++) {
                        int bi = -1, bc = -1;
                        for (int q = 0; q < nc; q++) { int sl = dslot[q]; if (dcount[sl] > bc) { bc = dcount[sl]; bi = q; } }
                        if (bi < 0 || bc <= 0) break;
                        int sl = dslot[bi];
                        uint64_t key = dkey[sl];
                        int strand = (int)(key >> 63); int d = (int)(key & 0xFFFFFFFFu); uint32_t cg = (uint32_t)((key >> 40) & 0xFF);
                        dcount[sl] = -1;
                        // build oriented sequence for interval [lo,hi)
                        uint8_t *seq = (uint8_t*)malloc(n); int ref_start;
                        if (strand == 0) { memcpy(seq, run + lo, n); ref_start = lo + d; }
                        else { for (int q = 0; q < n; q++) seq[q] = 3 - run[hi - 1 - q]; ref_start = (int)(rl - hi) + d; }
                        // clip ref_start range
                        if (ref_start < -BAND || (int64_t)ref_start + n + BAND > (int64_t)ref.seq_len_arr[cg]) { free(seq); continue; }
                        Seg sg = align_banded(seq, n, strand, cg, ref_start, NULL, NULL, NULL, NULL, NULL, NULL);
                        free(seq);
                        if (!sg.ok) { free(sg.path); continue; }
                        // map seq segment coords back to run coords
                        int run_a, run_b;
                        if (strand == 0) { run_a = lo + sg.s; run_b = lo + sg.e; }
                        else { run_a = hi - sg.e; run_b = hi - sg.s; }
                        int slen = run_b - run_a;
                        int tot = sg.matches + sg.mm + sg.ins + sg.del;
                        int score = sg.matches - 4 * sg.mm - 4 * sg.ins - 4 * sg.del;
                        if (slen >= 16 && tot > 0 && (double)sg.matches / tot >= 0.70 && score > bestscore) {
                            free(bestseg.path);
                            bestscore = score; bestseg = sg; bestseg.s = run_a; bestseg.e = run_b;
                        } else free(sg.path);
                    }
                    if (bestseg.ok && bestscore > 0) {
                        int slen = bestseg.e - bestseg.s;
                        if (dumpf) {
                            uint32_t hdr[6] = {(uint32_t)(clip_global + bestseg.s), (uint32_t)slen, (uint32_t)bestseg.strand, (uint32_t)bestseg.contig, (uint32_t)bestseg.rstart, (uint32_t)(bestseg.rend - bestseg.rstart)};
                            fwrite(hdr, 4, 6, dumpf);
                            uint32_t pn = (uint32_t)bestseg.path_n;
                            fwrite(&pn, 4, 1, dumpf);
                            fwrite(bestseg.path, 1, pn, dumpf);
                        }
                        aligned_bases += slen; match_bases += bestseg.matches; mm_bases += bestseg.mm; ins_bases += bestseg.ins; del_bases += bestseg.del;
                        segs++; any_aligned = 1;
                        { int sl2 = bestseg.e - bestseg.s; int b = sl2 < 16 ? 0 : sl2 < 32 ? 1 : sl2 < 64 ? 2 : sl2 < 128 ? 3 : sl2 < 256 ? 4 : sl2 < 512 ? 5 : sl2 < 2048 ? 6 : 7; seg_len_hist[b] += sl2; seg_cnt_hist[b]++; }
                        if (0 && rl > 400) fprintf(stderr, "  SEG rec %d runlen %u [%d,%d) len %d strand %d contig %u matches %d mm %d ins %d del %d\n", i, rl, bestseg.s, bestseg.e, bestseg.e-bestseg.s, bestseg.strand, bestseg.contig, bestseg.matches, bestseg.mm, bestseg.ins, bestseg.del);
                        seg_meta_bytes += 5; // strand+contig flag + refpos delta ~3B + len ~1B estimate
                        ident_sum += (double)bestseg.matches / (bestseg.matches + bestseg.mm + bestseg.ins + bestseg.del);
                        // push left/right
                        if (bestseg.s - lo >= 16 && sp_top < 126) { stack[sp_top][0] = lo; stack[sp_top][1] = bestseg.s; sp_top++; } else if (bestseg.s > lo) lit_bases += bestseg.s - lo;
                        if (hi - bestseg.e >= 16 && sp_top < 126) { stack[sp_top][0] = bestseg.e; stack[sp_top][1] = hi; sp_top++; } else if (bestseg.e < hi) lit_bases += hi - bestseg.e;
                        free(bestseg.path); bestseg.path = NULL;
                    } else {
                        if (n > 64) {
                            int mid = lo + n / 2;
                            if (sp_top < 126) { stack[sp_top][0] = lo; stack[sp_top][1] = mid; sp_top++; }
                            if (sp_top < 126) { stack[sp_top][0] = mid; stack[sp_top][1] = hi; sp_top++; }
                        } else lit_bases += n;
                    }
                }
                clip_global += rl;
                if (any_aligned) runs_aligned++;
            } else if (op == 0 || op == 7 || op == 8 || op == 1) sp += len;
            if (sp >= L) break;
        }
    }
    printf("runs %llu clip_bases %llu aligned_bases %llu (%.3f) matches %llu mm %llu ins %llu del %llu segs %llu runs_aligned %llu lit_bases %llu\n",
        (unsigned long long)runs, (unsigned long long)clip_bases, (unsigned long long)aligned_bases, (double)aligned_bases / clip_bases,
        (unsigned long long)match_bases, (unsigned long long)mm_bases, (unsigned long long)ins_bases, (unsigned long long)del_bases,
        (unsigned long long)segs, (unsigned long long)runs_aligned, (unsigned long long)lit_bases);
    fprintf(stderr, "run_len buckets (cnt, bases):");
    for (int b = 0; b < 8; b++) fprintf(stderr, " [%llu,%llu]", (unsigned long long)run_cnt_hist[b], (unsigned long long)run_len_hist[b]);
    fprintf(stderr, "\nseg_len buckets (cnt, bases):");
    for (int b = 0; b < 8; b++) fprintf(stderr, " [%llu,%llu]", (unsigned long long)seg_cnt_hist[b], (unsigned long long)seg_len_hist[b]);
    fprintf(stderr, "\n");
    if (dumpf) fclose(dumpf);
    double tot_bits = match_bases * 0.07 + mm_bases * 3.0 + ins_bases * 2.5 + seg_meta_bytes * 8.0;
    double lit_bytes = lit_bases * (1204939.0 / 5567880.0);
    printf("est: meta %llu B + bits %.0f B + lit %.0f B = %.0f B (current 1,204,939 B)\n", (unsigned long long)seg_meta_bytes, tot_bits / 8, lit_bytes, seg_meta_bytes + tot_bits / 8 + lit_bytes);
    return 0;
}
