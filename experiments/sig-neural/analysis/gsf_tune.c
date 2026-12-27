// Gaussian-sum filter (Bayesian jump-process filter) predictive NLL exploration.
#include "scm_pred.h"

typedef struct { double mu, v, w; int age; } Comp;

static inline double gauss_cdf(double x, double mu, double v) {
    return 0.5 * erfc(-(x - mu) / sqrt(2.0 * v));
}

typedef struct {
    double lam, sigj, ql;
    int K;
    double hazard_a, hazard_b, hazard_c;
    double sigj2, w2;
} Params;

static inline double hazard(const Params *p, int age) {
    double l = p->lam;
    if (p->hazard_b > 0) l = p->hazard_a + p->hazard_b * exp(-(double)age / p->hazard_c);
    if (l < 1e-6) l = 1e-6; if (l > 0.999) l = 0.999;
    return l;
}

// min-heap of size K by weight
typedef struct { Comp c[256]; int n; int K; } Heap;
static inline void heap_push(Heap *h, Comp x) {
    if (h->n < h->K) {
        int i = h->n++;
        h->c[i] = x;
        while (i > 0) { int p = (i - 1) >> 1; if (h->c[p].w <= h->c[i].w) break; Comp t = h->c[p]; h->c[p] = h->c[i]; h->c[i] = t; i = p; }
    } else if (x.w > h->c[0].w) {
        h->c[0] = x;
        int i = 0;
        for (;;) {
            int l = 2 * i + 1, r = l + 1, m = i;
            if (l < h->n && h->c[l].w < h->c[m].w) m = l;
            if (r < h->n && h->c[r].w < h->c[m].w) m = r;
            if (m == i) break;
            Comp t = h->c[m]; h->c[m] = h->c[i]; h->c[i] = t; i = m;
        }
    }
}

static double run_read(const int16_t *s, uint32_t n, const Params *p, double sign_read, double *out_nll_disc) {
    int K = p->K;
    Comp c[256];
    int cn = 1;
    c[0].mu = s[0]; c[0].v = sign_read * sign_read; c[0].w = 1.0; c[0].age = 0;
    double nll = 0.0, nll_disc = 0.0;
    double sn2 = sign_read * sign_read;
    int want_disc = out_nll_disc != NULL;
    for (uint32_t t = 1; t < n; t++) {
        double x = s[t];
        Heap h; h.n = 0; h.K = K;
        double maxlp = -1e300;
        double lps[256];
        Comp kids[256]; int nk = 0;
        for (int i = 0; i < cn; i++) {
            double lam = hazard(p, c[i].age);
            double lw = log(c[i].w);
            double l1 = lw + log(1.0 - lam), l2 = lw + log(lam);
            kids[nk] = c[i]; kids[nk].v = c[i].v + p->ql; kids[nk].age = c[i].age + 1;
            lps[nk] = l1 - 0.5 * log(2.0 * M_PI * (kids[nk].v + sn2)) - 0.5 * (x - kids[nk].mu) * (x - kids[nk].mu) / (kids[nk].v + sn2);
            if (lps[nk] > maxlp) maxlp = lps[nk];
            nk++;
            kids[nk] = c[i]; kids[nk].v = c[i].v + p->ql + p->sigj * p->sigj; kids[nk].age = 0;
            lps[nk] = l2 - 0.5 * log(2.0 * M_PI * (kids[nk].v + sn2)) - 0.5 * (x - kids[nk].mu) * (x - kids[nk].mu) / (kids[nk].v + sn2);
            if (lps[nk] > maxlp) maxlp = lps[nk];
            nk++;
        }
        double sum = 0.0;
        double ev[256];
        for (int i = 0; i < nk; i++) { ev[i] = exp(lps[i] - maxlp); sum += ev[i]; }
        nll -= (maxlp + log(sum)) / log(2.0);
        if (want_disc) {
            double psum = 0.0;
            for (int i = 0; i < nk; i++) {
                double sv = kids[i].v + sn2;
                double pm = gauss_cdf(x + 0.5, kids[i].mu, sv) - gauss_cdf(x - 0.5, kids[i].mu, sv);
                psum += exp(lps[i]) * pm;
            }
            if (psum < 1e-300) psum = 1e-300;
            nll_disc -= log2(psum);
        }
        double inv = 1.0 / sum;
        for (int i = 0; i < nk; i++) {
            double sv = kids[i].v + sn2;
            double d = x - kids[i].mu;
            double Kk = kids[i].v / sv;
            kids[i].mu = kids[i].mu + Kk * d;
            kids[i].v = (1.0 - Kk) * kids[i].v;
            kids[i].w = ev[i] * inv;
            heap_push(&h, kids[i]);
        }
        cn = h.n;
        for (int i = 0; i < cn; i++) c[i] = h.c[i];
        double ws = 0; for (int i = 0; i < cn; i++) ws += c[i].w;
        for (int i = 0; i < cn; i++) c[i].w /= ws;
    }
    if (out_nll_disc) *out_nll_disc = nll_disc;
    return nll;
}

static double scm1_nll(const int16_t *s, uint32_t n) {
    ReadSigma rs = read_sigma(s, n);
    SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
    double bits = 0;
    for (uint32_t i = 1; i < n; i++) {
        int32_t x = s[i];
        int32_t ri = x - pred_round(&p);
        uint32_t sy = sym_of(ri);
        int eb = eb_of(sy);
        // crude: use empirical global distribution? just return symbol+eb via global table computed outside; here use Laplace approx
        // placeholder: Gaussian with sigma=12.5
        bits += 0.5 * log2(2 * M_PI * M_E * 12.5 * 12.5);
        (void)sy; (void)eb;
        pred_update(&p, x, ri);
    }
    return bits;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    int max_reads = argc > 2 ? atoi(argv[2]) : 5;
    Corpus c = load_corpus(path);
    if (max_reads > (int)c.n_reads) max_reads = (int)c.n_reads;
    double *rsig = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        uint32_t hist[1024] = {0}; uint32_t tot = 0;
        uint32_t step = n > 8192 ? (n - 1) / 8192 : 1;
        for (uint32_t i = 1; i < n; i += step) {
            int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d;
            hist[d > 1023 ? 1023 : d]++; tot++;
        }
        uint32_t cum = 0, med = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= (tot + 1) / 2) { med = b; break; } }
        double sg = med / 0.6745 / sqrt(2.0);
        if (sg < 5) sg = 5; if (sg > 30) sg = 30;
        rsig[r] = sg;
    }
    size_t N = 0; for (int r = 0; r < max_reads; r++) N += c.lens[r] - 1;
    Params base = { .lam = 0.05, .sigj = 100.0, .ql = 0.0, .K = 12, .hazard_a = 0, .hazard_b = 0, .hazard_c = 10, .sigj2 = 0, .w2 = 0 };
    double lams[] = {0.02, 0.04, 0.06, 0.09};
    double sigjs[] = {60, 90, 120};
    double signs[] = {10, 12, 14};
    int grid_reads = 1;
    size_t Ng = 0; for (int r = 0; r < grid_reads; r++) Ng += c.lens[r] - 1;
    double best = 1e9; Params bestp = base;
    for (int il = 0; il < 4; il++) for (int ij = 0; ij < 3; ij++) for (int in = 0; in < 3; in++) {
        Params p = base; p.lam = lams[il]; p.sigj = sigjs[ij];
        double totd = 0;
        for (int r = 0; r < grid_reads; r++) totd += run_read(c.sigs[r], c.lens[r], &p, signs[in], NULL);
        double bpsd = totd / Ng;
        if (bpsd < best) { best = bpsd; bestp = p; bestp.hazard_a = signs[in]; }
    }
    printf("best grid: lam=%.3f sigj=%.0f sign=%.0f disc=%.4f\n", bestp.lam, bestp.sigj, bestp.hazard_a, best);
    Params p = bestp; double sign = bestp.hazard_a; p.hazard_a = 0; p.K = 24;
    int ref_reads = max_reads < 2 ? max_reads : 2;
    size_t Nr = 0; for (int r = 0; r < ref_reads; r++) Nr += c.lens[r] - 1;
    for (int it = 0; it < 3; it++) {
        double bestv = 1e9; Params bp = p; double bs = sign;
        for (int dl = -1; dl <= 1; dl++) for (int dj = -1; dj <= 1; dj++) for (int dn = -1; dn <= 1; dn++) {
            Params q = p;
            q.lam = p.lam * (1.0 + 0.1 * dl);
            q.sigj = p.sigj * (1.0 + 0.1 * dj);
            double sg = sign + 0.5 * dn;
            if (q.lam <= 0.005 || q.lam > 0.3 || sg < 6 || sg > 20) continue;
            double totd = 0;
            for (int r = 0; r < ref_reads; r++) totd += run_read(c.sigs[r], c.lens[r], &q, sg, NULL);
            double v = totd / Nr;
            if (v < bestv) { bestv = v; bp = q; bs = sg; }
        }
        p = bp; sign = bs;
        printf("refine %d: lam=%.4f sigj=%.1f sign=%.2f disc=%.4f\n", it, p.lam, p.sigj, sign, bestv);
    }
    printf("K sweep:\n");
    for (int K = 4; K <= 64; K *= 2) {
        Params q = p; q.K = K;
        double totd = 0;
        for (int r = 0; r < ref_reads; r++) totd += run_read(c.sigs[r], c.lens[r], &q, sign, NULL);
        printf("  K=%d cont=%.4f\n", K, totd / Nr);
    }
    printf("hazard sweep:\n");
    for (int h = 0; h < 6; h++) {
        Params q = p;
        if (h == 0) { q.hazard_a = 0; q.hazard_b = 0; }
        else { q.hazard_a = p.lam * 0.5; q.hazard_b = p.lam * 1.0; q.hazard_c = 3.0 * h; }
        double totd = 0;
        for (int r = 0; r < ref_reads; r++) totd += run_read(c.sigs[r], c.lens[r], &q, sign, NULL);
        printf("  h=%d a=%.4f b=%.4f c=%.1f cont=%.4f\n", h, q.hazard_a, q.hazard_b, q.hazard_c, totd / Nr);
    }
    printf("per-read sigma test:\n");
    {
        Params q = p;
        double totd = 0;
        for (int r = 0; r < ref_reads; r++) totd += run_read(c.sigs[r], c.lens[r], &q, rsig[r], NULL);
        printf("  per-read robust sigma cont=%.4f\n", totd / Nr);
    }
    printf("second jump component sweep:\n");
    for (int w = 0; w < 4; w++) {
        Params q = p;
        if (w == 0) { q.w2 = 0; }
        else { q.w2 = 0.3; q.sigj2 = 20.0 * w; }
        double totd = 0;
        for (int r = 0; r < ref_reads; r++) totd += run_read(c.sigs[r], c.lens[r], &q, sign, NULL);
        printf("  w2=%.2f sigj2=%.0f cont=%.4f\n", q.w2, q.sigj2, totd / Nr);
    }
    return 0;
}
