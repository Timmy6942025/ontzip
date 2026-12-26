// Minimizer-based intra-block cross-read overlap analysis for FASTQ sequences.
// Reads FASTQ on stdin (4-line records), indexes minimizers of forward strands
// per block, queries forward + reverse-complement minimizers of each read
// against earlier reads in the same block, extends exact matches (optionally
// through mismatches), and computes exact order-8 / order-10 conditional costs
// of matched vs literal bases plus a concrete token cost.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#define MAX_DEPTH 64
#define MAX_CAND 8192

typedef struct {
    uint32_t seg;   // 2*read + strand (indexed strand is always 0 = forward)
    uint32_t pos;   // k-mer start in segment
    int32_t next;
} Entry;

static inline uint8_t comp_base(uint8_t b) { return (uint8_t)(3 - b); }

static inline int match_len_fwd(const uint8_t *a, const uint8_t *b, int maxlen) {
    int l = 0;
    while (l + 8 <= maxlen) {
        uint64_t x, y;
        memcpy(&x, a + l, 8);
        memcpy(&y, b + l, 8);
        if (x != y) {
            uint64_t z = x ^ y;
            return l + (__builtin_ctzll(z) >> 3);
        }
        l += 8;
    }
    while (l < maxlen && a[l] == b[l]) l++;
    return l;
}

static inline int match_len_rc(const uint8_t *q, const uint8_t *r, int maxlen) {
    // compare q[t] with comp(r[maxlen-1-t])? not used; see inline loops
    (void)q; (void)r; (void)maxlen;
    return 0;
}

typedef struct {
    uint64_t key;
    uint32_t pos;
} Min;

// compute minimizers of s[0..L) with k-mer length k and window w
static int compute_minimizers(const uint8_t *s, int L, int k, int w, Min *out, int cap) {
    int n = L - k + 1;
    if (n <= 0) return 0;
    uint64_t mask = (k >= 32) ? ~0ULL : ((1ULL << (2 * k)) - 1);
    uint64_t code = 0;
    for (int j = 0; j < k; j++) code = (code << 2) | s[j];
    // rolling codes array
    uint64_t *codes = (uint64_t *)malloc((size_t)n * sizeof(uint64_t));
    if (!codes) { fprintf(stderr, "oom codes\n"); exit(1); }
    codes[0] = code;
    for (int i = 1; i < n; i++) {
        code = ((code << 2) | s[i + k - 1]) & mask;
        codes[i] = code;
    }
    int *dq = (int *)malloc((size_t)n * sizeof(int));
    if (!dq) { fprintf(stderr, "oom dq\n"); exit(1); }
    int head = 0, tail = 0;
    int cnt = 0;
    int last_pos = -1;
    for (int i = 0; i < n; i++) {
        while (tail > head && codes[dq[tail - 1]] > codes[i]) tail--;
        dq[tail++] = i;
        if (dq[head] <= i - w) head++;
        if (i >= w - 1) {
            int p = dq[head];
            if (p != last_pos) {
                if (cnt < cap) { out[cnt].key = codes[p]; out[cnt].pos = (uint32_t)p; cnt++; }
                last_pos = p;
            }
        }
    }
    free(codes);
    free(dq);
    return cnt;
}

typedef struct {
    int q_start;
    int len;
    int ref_read;
    int ref_pos;
    int strand;     // 0 = fwd, 1 = rc (query matches RC(ref))
    int mm_count;
    int mm_pos[16];
} Match;

static int cmp_match(const void *a, const void *b) {
    const Match *x = (const Match *)a, *y = (const Match *)b;
    if (x->len != y->len) return y->len - x->len;
    return x->q_start - y->q_start;
}

int main(int argc, char **argv) {
    int K = (argc > 1) ? atoi(argv[1]) : 15;
    int W = (argc > 2) ? atoi(argv[2]) : 10;
    long long block_size = (argc > 3) ? atoll(argv[3]) : 0;
    int min_match = (argc > 4) ? atoi(argv[4]) : 32;
    int allow_mm = (argc > 5) ? atoi(argv[5]) : 1;
    int max_mm = 4;

    size_t cap = 140000000;
    uint8_t *fwd = (uint8_t *)malloc(cap);
    if (!fwd) { fprintf(stderr, "oom fwd\n"); return 1; }
    size_t N = 0;
    int n_reads = 0, cap_reads = 10000;
    int64_t *offsets = (int64_t *)malloc(cap_reads * sizeof(int64_t));
    int *lengths = (int *)malloc(cap_reads * sizeof(int));
    int64_t *raw_off = (int64_t *)malloc(cap_reads * sizeof(int64_t));
    char *line = NULL;
    size_t linecap = 0;
    ssize_t len;
    int lineno = 0;
    int64_t raw_pos = 0;
    while ((len = getline(&line, &linecap, stdin)) != -1) {
        raw_pos += len;
        if (lineno % 4 == 1) {
            while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r')) len--;
            if (N + (size_t)len > cap) {
                while (N + (size_t)len > cap) cap *= 2;
                fwd = (uint8_t *)realloc(fwd, cap);
                if (!fwd) { fprintf(stderr, "oom realloc\n"); return 1; }
            }
            if (n_reads >= cap_reads) {
                cap_reads *= 2;
                offsets = (int64_t *)realloc(offsets, cap_reads * sizeof(int64_t));
                lengths = (int *)realloc(lengths, cap_reads * sizeof(int));
                raw_off = (int64_t *)realloc(raw_off, cap_reads * sizeof(int64_t));
            }
            offsets[n_reads] = (int64_t)N;
            lengths[n_reads] = (int)len;
            raw_off[n_reads] = raw_pos;
            for (ssize_t j = 0; j < len; j++) {
                uint8_t c = (uint8_t)line[j];
                uint8_t b = 4;
                if (c == 'A') b = 0; else if (c == 'C') b = 1; else if (c == 'G') b = 2; else if (c == 'T') b = 3;
                fwd[N + (size_t)j] = b;
            }
            N += (size_t)len;
            n_reads++;
        }
        lineno++;
    }
    free(line);
    fprintf(stderr, "read %d reads, %zu bases, k=%d w=%d block=%lld min=%d mm=%d\n", n_reads, N, K, W, block_size, min_match, allow_mm);

    // order-8 and order-10 counts (per-read reset, context 0 for first k bases)
    uint32_t *c8 = (uint32_t *)calloc((size_t)65536 * 4, sizeof(uint32_t));
    uint32_t *c10 = (uint32_t *)calloc((size_t)(1u << 20) * 4, sizeof(uint32_t));
    uint64_t *c0 = (uint64_t *)calloc(4, sizeof(uint64_t));
    if (!c8 || !c10 || !c0) { fprintf(stderr, "oom counts\n"); return 1; }
    for (int r = 0; r < n_reads; r++) {
        const uint8_t *s = fwd + offsets[r];
        int L = lengths[r];
        uint32_t ctx8 = 0, ctx10 = 0;
        for (int i = 0; i < L; i++) {
            uint8_t b = s[i];
            if (b < 4) {
                c0[b]++;
                if (i >= 8) c8[(size_t)ctx8 * 4 + b]++;
                if (i >= 10) c10[(size_t)ctx10 * 4 + b]++;
            }
            ctx8 = ((ctx8 << 2) | (b & 3)) & 65535u;
            ctx10 = ((ctx10 << 2) | (b & 3)) & 1048575u;
        }
    }
    // precompute total counts and log-prob tables
    double *lp8 = (double *)malloc((size_t)65536 * 4 * sizeof(double));
    double *lp10 = (double *)malloc((size_t)(1u << 20) * 4 * sizeof(double));
    double *lp0 = (double *)malloc(4 * sizeof(double));
    if (!lp8 || !lp10 || !lp0) { fprintf(stderr, "oom lp\n"); return 1; }
    uint64_t tot0 = c0[0] + c0[1] + c0[2] + c0[3];
    for (int b = 0; b < 4; b++) lp0[b] = -log2(((double)c0[b] + 0.5) / ((double)tot0 + 2.0));
    for (size_t ctx = 0; ctx < 65536; ctx++) {
        uint64_t t = 0;
        for (int b = 0; b < 4; b++) t += c8[ctx * 4 + b];
        for (int b = 0; b < 4; b++) lp8[ctx * 4 + b] = -log2(((double)c8[ctx * 4 + b] + 0.5) / ((double)t + 2.0));
    }
    for (size_t ctx = 0; ctx < (1u << 20); ctx++) {
        uint64_t t = 0;
        for (int b = 0; b < 4; b++) t += c10[ctx * 4 + b];
        for (int b = 0; b < 4; b++) lp10[ctx * 4 + b] = -log2(((double)c10[ctx * 4 + b] + 0.5) / ((double)t + 2.0));
    }
    // total order-8/10 cost over all bases
    double total_cost8 = 0.0, total_cost10 = 0.0;
    for (int r = 0; r < n_reads; r++) {
        const uint8_t *s = fwd + offsets[r];
        int L = lengths[r];
        uint32_t ctx8 = 0, ctx10 = 0;
        for (int i = 0; i < L; i++) {
            uint8_t b = s[i];
            if (b < 4) {
                if (i >= 8) total_cost8 += lp8[(size_t)ctx8 * 4 + b];
                else total_cost8 += lp0[b];
                if (i >= 10) total_cost10 += lp10[(size_t)ctx10 * 4 + b];
                else total_cost10 += lp0[b];
            }
            ctx8 = ((ctx8 << 2) | (b & 3)) & 65535u;
            ctx10 = ((ctx10 << 2) | (b & 3)) & 1048575u;
        }
    }
    fprintf(stderr, "total order8=%.6f bits/base order10=%.6f bits/base\n", total_cost8 / (double)N, total_cost10 / (double)N);

    // minimizer hash table
    const int HBITS = (block_size == 0) ? 25 : 23;
    const uint32_t HSIZE = 1u << HBITS;
    uint64_t *hkey = (uint64_t *)calloc(HSIZE, sizeof(uint64_t));
    int32_t *hhead = (int32_t *)malloc(HSIZE * sizeof(int32_t));
    if (!hkey || !hhead) { fprintf(stderr, "oom hash\n"); return 1; }
    memset(hhead, 0xFF, HSIZE * sizeof(int32_t));
    size_t ecap = 40000000;
    Entry *entries = (Entry *)malloc(ecap * sizeof(Entry));
    if (!entries) { fprintf(stderr, "oom entries\n"); return 1; }
    size_t n_entries = 0;

    // per-read minimizer buffers
    int maxL = 0;
    for (int r = 0; r < n_reads; r++) if (lengths[r] > maxL) maxL = lengths[r];
    Min *mins = (Min *)malloc((size_t)(maxL + 8) * sizeof(Min));
    Min *mins_rc = (Min *)malloc((size_t)(maxL + 8) * sizeof(Min));
    uint8_t *rcbuf = (uint8_t *)malloc((size_t)maxL + 8);
    Match *cands = (Match *)malloc(MAX_CAND * sizeof(Match));
    if (!mins || !mins_rc || !rcbuf || !cands) { fprintf(stderr, "oom buffers\n"); return 1; }

    // stats
    long long n_blocks = 0;
    long long reads_with_seed = 0, reads_with_match = 0;
    long long seed_hits = 0, seed_hits_cross = 0;
    long long matches = 0, match_bases = 0;
    long long mm_total = 0;
    long long len_cnt[10] = {0}, len_bases[10] = {0};
    long long rc_cnt = 0, rc_bases = 0, fwd_cnt = 0, fwd_bases = 0;
    long long intra_cnt = 0, intra_bases = 0;
    double matched_cost8 = 0.0, matched_cost10 = 0.0;
    double token_bits = 0.0, literal_cost8 = 0.0, literal_cost10 = 0.0;
    double flag_bits = 0.0;
    long long lit_tokens = 0, match_tokens = 0;
    long long max_match = 0;
    long long reads_matched_ge[6] = {0}; // thresholds 32,64,128,256,512,1024
    int thr[6] = {32, 64, 128, 256, 512, 1024};

    int block_start = 0;
    while (block_start < n_reads) {
        int block_end = block_start + 1;
        if (block_size > 0) {
            int64_t b0 = raw_off[block_start];
            while (block_end < n_reads && (raw_off[block_end] - b0) < block_size) block_end++;
        } else {
            block_end = n_reads;
        }
        int nb = block_end - block_start;
        n_blocks++;
        // reset hash
        memset(hhead, 0xFF, HSIZE * sizeof(int32_t));
        memset(hkey, 0, HSIZE * sizeof(uint64_t));
        n_entries = 0;
        // index forward minimizers of all reads in block
        for (int r = block_start; r < block_end; r++) {
            const uint8_t *s = fwd + offsets[r];
            int L = lengths[r];
            int nm = compute_minimizers(s, L, K, W, mins, maxL + 8);
            for (int m = 0; m < nm; m++) {
                uint64_t key = mins[m].key + 1;
                uint32_t h = (uint32_t)((key * 0x9E3779B97F4A7C15ULL) >> (64 - HBITS));
                while (hkey[h] != 0 && hkey[h] != key) h = (h + 1) & (HSIZE - 1);
                if (hkey[h] == 0) { hkey[h] = key; hhead[h] = -1; }
                if (n_entries >= ecap) {
                    ecap *= 2;
                    entries = (Entry *)realloc(entries, ecap * sizeof(Entry));
                    if (!entries) { fprintf(stderr, "oom entries grow\n"); return 1; }
                }
                entries[n_entries].seg = (uint32_t)(2 * r);
                entries[n_entries].pos = mins[m].pos;
                entries[n_entries].next = hhead[h];
                hhead[h] = (int32_t)n_entries;
                n_entries++;
            }
        }
        // query each read against earlier reads in block
        for (int r = block_start; r < block_end; r++) {
            const uint8_t *s = fwd + offsets[r];
            int L = lengths[r];
            int nm = compute_minimizers(s, L, K, W, mins, maxL + 8);
            for (int j = 0; j < L; j++) rcbuf[j] = comp_base(s[L - 1 - j]);
            int nmrc = compute_minimizers(rcbuf, L, K, W, mins_rc, maxL + 8);
            int ncand = 0;
            int had_seed = 0;
            for (int pass = 0; pass < 2; pass++) {
                Min *mm = (pass == 0) ? mins : mins_rc;
                int nmm = (pass == 0) ? nm : nmrc;
                for (int m = 0; m < nmm; m++) {
                    uint64_t key = mm[m].key + 1;
                    uint32_t h = (uint32_t)((key * 0x9E3779B97F4A7C15ULL) >> (64 - HBITS));
                    while (hkey[h] != 0 && hkey[h] != key) h = (h + 1) & (HSIZE - 1);
                    if (hkey[h] != key) continue;
                    int depth = 0;
                    for (int32_t e = hhead[h]; e >= 0 && depth < MAX_DEPTH; e = entries[e].next, depth++) {
                        int rr = (int)(entries[e].seg / 2);
                        if (rr >= r) continue; // only earlier reads in block (cross-read, no self)
                        seed_hits++;
                        seed_hits_cross++;
                        had_seed = 1;
                        int p = (int)entries[e].pos;
                        int q = (int)mm[m].pos;
                        int Lr = lengths[rr];
                        const uint8_t *rs = fwd + offsets[rr];
                        if (pass == 0) {
                            // exact extension fwd
                            int left = 0;
                            while (q - left - 1 >= 0 && p - left - 1 >= 0 && s[q - left - 1] == rs[p - left - 1]) left++;
                            int right = K;
                            while (q + right < L && p + right < Lr && s[q + right] == rs[p + right]) right++;
                            int ml = left + right;
                            if (ml >= min_match && ncand < MAX_CAND) {
                                Match *c = &cands[ncand++];
                                c->q_start = q - left; c->len = ml; c->ref_read = rr; c->ref_pos = p - left;
                                c->strand = 0; c->mm_count = 0;
                            }
                        } else {
                            // query RC matches ref forward: Qrc[q..] == Ref[p..]
                            int left = 0;
                            while (q - left - 1 >= 0 && p - left - 1 >= 0 && rcbuf[q - left - 1] == rs[p - left - 1]) left++;
                            int right = K;
                            while (q + right < L && p + right < Lr && rcbuf[q + right] == rs[p + right]) right++;
                            int ml = left + right;
                            if (ml >= min_match && ncand < MAX_CAND) {
                                // Qrc[q-left .. q+right) == Ref[p-left .. p+right)
                                // Q forward interval: [L-(q+right), L-(q-left))
                                Match *c = &cands[ncand++];
                                c->q_start = L - (q + right);
                                c->len = ml;
                                c->ref_read = rr;
                                c->ref_pos = p - left;
                                c->strand = 1;
                                c->mm_count = 0;
                            }
                        }
                    }
                }
            }
            if (had_seed) reads_with_seed++;
            if (ncand == 0) {
                // whole read literal
                lit_tokens++;
                token_bits += 1.0 + 2.0 * floor(log2((double)L + 1.0)) + 1.0;
                // cost of literals
                uint32_t ctx8 = 0, ctx10 = 0;
                for (int i = 0; i < L; i++) {
                    uint8_t b = s[i];
                    if (b < 4) {
                        literal_cost8 += (i >= 8) ? lp8[(size_t)ctx8 * 4 + b] : lp0[b];
                        literal_cost10 += (i >= 10) ? lp10[(size_t)ctx10 * 4 + b] : lp0[b];
                    }
                    ctx8 = ((ctx8 << 2) | (b & 3)) & 65535u;
                    ctx10 = ((ctx10 << 2) | (b & 3)) & 1048575u;
                }
                continue;
            }
            qsort(cands, (size_t)ncand, sizeof(Match), cmp_match);
            // greedy non-overlapping selection on query
            int *sel = (int *)malloc((size_t)ncand * sizeof(int));
            int nsel = 0;
            // occupancy bitmap over read
            uint8_t *occ = (uint8_t *)calloc((size_t)L, 1);
            for (int c = 0; c < ncand; c++) {
                Match *mt = &cands[c];
                int qs = mt->q_start, qe = mt->q_start + mt->len;
                if (qs < 0 || qe > L) continue;
                int overlap = 0;
                for (int x = qs; x < qe; x++) if (occ[x]) { overlap = 1; break; }
                if (overlap) continue;
                // optional mismatch extension
                if (allow_mm) {
                    int mm = 0;
                    int mm_abs[16];
                    int Lr = lengths[mt->ref_read];
                    const uint8_t *rs = fwd + offsets[mt->ref_read];
                    int dir = (mt->strand == 0) ? 1 : -1;
                    int qs0 = mt->q_start, qe0 = qs0 + mt->len;
                    int qr = qe0, pr = (mt->strand == 0) ? (mt->ref_pos + mt->len) : (mt->ref_pos - 1);
                    int run_mm = 0;
                    while (qr < L && pr >= 0 && pr < Lr) {
                        uint8_t qb = s[qr];
                        uint8_t rb = (mt->strand == 0) ? rs[pr] : comp_base(rs[pr]);
                        if (qb == rb) { qr++; pr += dir; run_mm = 0; }
                        else {
                            if (mm >= max_mm || run_mm >= 2) break;
                            int newlen = qr - qs0 + 1;
                            if ((mm + 1) * 20 > newlen) break;
                            mm_abs[mm++] = qr;
                            qr++; pr += dir; run_mm++;
                        }
                    }
                    int ql = qs0 - 1, pl = (mt->strand == 0) ? (mt->ref_pos - 1) : (mt->ref_pos + mt->len);
                    run_mm = 0;
                    while (ql >= 0 && pl >= 0 && pl < Lr) {
                        uint8_t qb = s[ql];
                        uint8_t rb = (mt->strand == 0) ? rs[pl] : comp_base(rs[pl]);
                        if (qb == rb) { ql--; pl -= dir; run_mm = 0; }
                        else {
                            if (mm >= max_mm || run_mm >= 2) break;
                            int newlen = qr - ql;
                            if ((mm + 1) * 20 > newlen) break;
                            mm_abs[mm++] = ql;
                            ql--; pl -= dir; run_mm++;
                        }
                    }
                    int new_qs = ql + 1;
                    int new_len = qr - new_qs;
                    int new_ref_pos;
                    if (mt->strand == 0) new_ref_pos = mt->ref_pos - (qs0 - new_qs);
                    else new_ref_pos = mt->ref_pos - (qr - qe0);
                    mt->q_start = new_qs;
                    mt->len = new_len;
                    mt->ref_pos = new_ref_pos;
                    mt->mm_count = mm;
                    for (int z = 0; z < mm; z++) mt->mm_pos[z] = mm_abs[z] - new_qs;
                    qs = mt->q_start; qe = qs + mt->len;
                    if (qs < 0 || qe > L) continue;
                    overlap = 0;
                    for (int x = qs; x < qe; x++) if (occ[x]) { overlap = 1; break; }
                    if (overlap) continue;
                }
                for (int x = qs; x < qe; x++) occ[x] = 1;
                sel[nsel++] = c;
            }
            if (nsel > 0) reads_with_match++;
            // compute costs: literals vs matched
            int pos = 0;
            int sel_i = 0;
            int matched_ge[6] = {0,0,0,0,0,0};
            uint32_t ctx8 = 0, ctx10 = 0;
            // We need context at every position; walk the read once.
            // Build a per-position matched flag? Instead walk tokens in order.
            // sel is sorted by len desc, not position; sort selected by q_start.
            // simple insertion sort
            for (int a = 1; a < nsel; a++) {
                int key = sel[a];
                int b = a - 1;
                while (b >= 0 && cands[sel[b]].q_start > cands[key].q_start) { sel[b + 1] = sel[b]; b--; }
                sel[b + 1] = key;
            }
            int cur = 0;
            for (int t = 0; t < nsel; t++) {
                Match *mt = &cands[sel[t]];
                int qs = mt->q_start, qe = qs + mt->len;
                if (qs > cur) {
                    // literal run [cur, qs)
                    int runlen = qs - cur;
                    lit_tokens++;
                    token_bits += 1.0 + 2.0 * floor(log2((double)runlen + 1.0)) + 1.0;
                    for (int i = cur; i < qs; i++) {
                        uint8_t b = s[i];
                        if (b < 4) {
                            literal_cost8 += (i >= 8) ? lp8[(size_t)ctx8 * 4 + b] : lp0[b];
                            literal_cost10 += (i >= 10) ? lp10[(size_t)ctx10 * 4 + b] : lp0[b];
                        }
                        ctx8 = ((ctx8 << 2) | (b & 3)) & 65535u;
                        ctx10 = ((ctx10 << 2) | (b & 3)) & 1048575u;
                    }
                }
                // match token
                match_tokens++;
                matches++;
                match_bases += mt->len;
                mm_total += mt->mm_count;
                if (mt->len > max_match) max_match = mt->len;
                if (mt->strand == 0) { fwd_cnt++; fwd_bases += mt->len; } else { rc_cnt++; rc_bases += mt->len; }
                int lb;
                if (mt->len < 32) lb = 0; else if (mt->len < 64) lb = 1; else if (mt->len < 128) lb = 2;
                else if (mt->len < 256) lb = 3; else if (mt->len < 512) lb = 4; else if (mt->len < 1024) lb = 5;
                else if (mt->len < 4096) lb = 6; else if (mt->len < 16384) lb = 7; else if (mt->len < 65536) lb = 8; else lb = 9;
                len_cnt[lb]++; len_bases[lb] += mt->len;
                for (int z = 0; z < 6; z++) if (mt->len >= thr[z]) matched_ge[z] = 1;
                // token bits: flag(1) + strand(1) + ref_read_idx log2(nb) + ref_pos log2(Lr) + gamma(len) + mm count(2) + mm positions
                int Lr = lengths[mt->ref_read];
                double tb = 1.0 + 1.0 + log2((double)nb + 1.0) + log2((double)Lr + 1.0) + 2.0 * floor(log2((double)mt->len + 1.0)) + 1.0 + 2.0;
                tb += (double)mt->mm_count * log2((double)mt->len + 1.0);
                token_bits += tb;
                // matched base costs under order-8/10
                for (int i = qs; i < qe; i++) {
                    uint8_t b = s[i];
                    if (b < 4) {
                        matched_cost8 += (i >= 8) ? lp8[(size_t)ctx8 * 4 + b] : lp0[b];
                        matched_cost10 += (i >= 10) ? lp10[(size_t)ctx10 * 4 + b] : lp0[b];
                    }
                    ctx8 = ((ctx8 << 2) | (b & 3)) & 65535u;
                    ctx10 = ((ctx10 << 2) | (b & 3)) & 1048575u;
                }
                cur = qe;
            }
            if (cur < L) {
                int runlen = L - cur;
                lit_tokens++;
                token_bits += 1.0 + 2.0 * floor(log2((double)runlen + 1.0)) + 1.0;
                for (int i = cur; i < L; i++) {
                    uint8_t b = s[i];
                    if (b < 4) {
                        literal_cost8 += (i >= 8) ? lp8[(size_t)ctx8 * 4 + b] : lp0[b];
                        literal_cost10 += (i >= 10) ? lp10[(size_t)ctx10 * 4 + b] : lp0[b];
                    }
                    ctx8 = ((ctx8 << 2) | (b & 3)) & 65535u;
                    ctx10 = ((ctx10 << 2) | (b & 3)) & 1048575u;
                }
            }
            for (int z = 0; z < 6; z++) if (matched_ge[z]) reads_matched_ge[z]++;
            free(sel);
            free(occ);
        }
        block_start = block_end;
    }

    double total_bits8 = total_cost8;
    double total_bits10 = total_cost10;
    double lz_bits8 = literal_cost8 + token_bits;
    double lz_bits10 = literal_cost10 + token_bits;
    printf("k %d\n", K);
    printf("w %d\n", W);
    printf("block_size %lld\n", block_size);
    printf("min_match %d\n", min_match);
    printf("allow_mm %d\n", allow_mm);
    printf("n_reads %d\n", n_reads);
    printf("n_bases %zu\n", N);
    printf("n_blocks %lld\n", n_blocks);
    printf("reads_with_seed %lld\n", reads_with_seed);
    printf("reads_with_match %lld\n", reads_with_match);
    printf("seed_hits %lld\n", seed_hits);
    printf("matches %lld\n", matches);
    printf("match_bases %lld\n", match_bases);
    printf("match_frac %.6f\n", (double)match_bases / (double)N);
    printf("mismatches %lld\n", mm_total);
    printf("mismatch_rate %.6f\n", match_bases > 0 ? (double)mm_total / (double)match_bases : 0.0);
    printf("fwd_cnt %lld fwd_bases %lld\n", fwd_cnt, fwd_bases);
    printf("rc_cnt %lld rc_bases %lld\n", rc_cnt, rc_bases);
    printf("max_match %lld\n", max_match);
    const char *lb_names[10] = {"16-31","32-63","64-127","128-255","256-511","512-1023","1024-4095","4096-16383","16384-65535","65536+"};
    for (int b = 0; b < 10; b++) printf("len_hist %s %lld %lld\n", lb_names[b], len_cnt[b], len_bases[b]);
    for (int z = 0; z < 6; z++) printf("reads_ge_%d %lld\n", thr[z], reads_matched_ge[z]);
    printf("total_cost8_bits %.0f\n", total_bits8);
    printf("total_cost10_bits %.0f\n", total_bits10);
    printf("matched_cost8_bits %.0f\n", matched_cost8);
    printf("matched_cost10_bits %.0f\n", matched_cost10);
    printf("literal_cost8_bits %.0f\n", literal_cost8);
    printf("literal_cost10_bits %.0f\n", literal_cost10);
    printf("token_bits %.0f\n", token_bits);
    printf("lit_tokens %lld\n", lit_tokens);
    printf("match_tokens %lld\n", match_tokens);
    printf("lz_total8_bits %.0f\n", lz_bits8);
    printf("lz_total10_bits %.0f\n", lz_bits10);
    printf("delta8_bytes %.0f\n", (lz_bits8 - total_bits8) / 8.0);
    printf("delta10_bytes %.0f\n", (lz_bits10 - total_bits10) / 8.0);
    printf("order8_bytes %.0f\n", total_bits8 / 8.0);
    printf("order10_bytes %.0f\n", total_bits10 / 8.0);
    printf("lz8_bytes %.0f\n", lz_bits8 / 8.0);
    printf("lz10_bytes %.0f\n", lz_bits10 / 8.0);
    return 0;
}
