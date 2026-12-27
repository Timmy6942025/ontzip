// Compute SCM1 (1080-context static table) symbol+extra entropy on an ONTR or POD5 corpus in memory.
#include "scm_pred.h"
#ifdef USE_POD5
#include "pod5_load.h"
#endif

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
#ifdef USE_POD5
    Corpus c = (strstr(path, ".pod5") ? load_pod5_corpus(path) : load_corpus(path));
#else
    Corpus c = load_corpus(path);
#endif
    uint32_t *cnt = calloc((size_t)1080 * 144, sizeof(uint32_t));
    uint32_t tot[1080] = {0};
    double extra = 0; size_t N = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        if (n <= 1) continue;
        ReadSigma rs = read_sigma(s, n);
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = x - pred_round(&p);
            uint32_t cx = ctx_of(&p);
            uint32_t sy = sym_of(ri);
            cnt[(size_t)cx * 144 + sy]++; tot[cx]++;
            extra += eb_of(sy);
            pred_update(&p, x, ri);
            N++;
        }
    }
    double h = 0;
    for (int cx = 0; cx < 1080; cx++) if (tot[cx]) {
        double hc = 0;
        for (int sy = 0; sy < 144; sy++) if (cnt[(size_t)cx * 144 + sy]) {
            double pr = (double)cnt[(size_t)cx * 144 + sy] / tot[cx];
            hc -= pr * log2(pr);
        }
        h += hc * tot[cx];
    }
    double hsym = h / N, eb = extra / N;
    double total_bits = hsym + eb;
    double bytes = total_bits * N / 8.0 + 16 + c.n_reads * 54 + c.n_reads * 7 + 60000; // + ~60KB tables
    printf("corpus reads=%llu samples=%zu raw=%zu B\n", (unsigned long long)c.n_reads, c.total, c.total * 2);
    printf("SCM1: H(sym|ctx1080)=%.4f extra=%.4f total=%.4f bits/sample = %.0f B (incl ~60KB tables+meta)\n", hsym, eb, total_bits, bytes);
    return 0;
}
