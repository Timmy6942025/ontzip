#include "pod5_load.h"
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/wave2/plasmid_556.pod5";
    Corpus c = load_pod5_corpus(path);
    printf("pod5 reads=%llu samples=%zu raw=%zu B\n", (unsigned long long)c.n_reads, c.total, c.total * 2);
    for (int r = 0; r < 3 && r < (int)c.n_reads; r++) {
        int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        double mean = 0; for (uint32_t i = 0; i < n; i++) mean += s[i]; mean /= n;
        printf("read %d n=%u min=%d max=%d mean=%.1f\n", r, n, s[0], s[0], mean);
    }
    return 0;
}
