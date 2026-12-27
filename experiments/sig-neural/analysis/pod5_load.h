#ifndef POD5_LOAD_H
#define POD5_LOAD_H
#include "common.h"
#include "pod5_reader.h"

static Corpus load_pod5_corpus(const char *path) {
    char err[256] = {0};
    pod5_reader *r = pod5_open(path, err, sizeof(err));
    if (!r) { fprintf(stderr, "pod5_open: %s\n", err); exit(1); }
    uint64_t n_reads = pod5_num_reads(r);
    uint64_t total = pod5_num_samples(r);
    const char *lim = getenv("POD5_LIMIT");
    if (lim) { uint64_t L = strtoull(lim, NULL, 10); if (L < n_reads) { n_reads = L; total = 0; for (uint64_t i = 0; i < n_reads; i++) { pod5_read_meta mm; if (pod5_read_meta_at(r, i, &mm, err, sizeof(err)) != 0) exit(1); total += mm.n_samples; } } }
    Corpus c; memset(&c, 0, sizeof(c));
    c.n_reads = n_reads;
    c.sigs = malloc(sizeof(int16_t *) * n_reads);
    c.lens = malloc(sizeof(uint32_t) * n_reads);
    c.buf = malloc(16 + n_reads * 54);
    memcpy(c.buf, "ONTR", 4);
    uint32_t ver = 1; memcpy(c.buf + 4, &ver, 4);
    memcpy(c.buf + 8, &n_reads, 8);
    int16_t *samples = malloc(sizeof(int16_t) * (total ? total : 1));
    size_t pos = 16, sp = 0;
    for (uint64_t i = 0; i < n_reads; i++) {
        pod5_read_meta m;
        if (pod5_read_meta_at(r, i, &m, err, sizeof(err)) != 0) { fprintf(stderr, "meta %llu: %s\n", (unsigned long long)i, err); exit(1); }
        uint8_t *p = c.buf + pos;
        memcpy(p, m.read_id, 16); p += 16;
        memcpy(p, &m.channel, 2); p += 2;
        *p++ = m.well; *p++ = m.pore_type; *p++ = m.end_reason; *p++ = m.forced;
        memcpy(p, &m.read_number, 4); p += 4;
        memcpy(p, &m.start_sample, 8); p += 8;
        memcpy(p, &m.offset, 4); p += 4;
        memcpy(p, &m.scale, 4); p += 4;
        memcpy(p, &m.median_before, 4); p += 4;
        float zero = 0.0f; memcpy(p, &zero, 4); p += 4;
        memcpy(p, &m.n_samples, 4); p += 4;
        pos += 54;
        int64_t got = pod5_read_signal_at(r, i, samples + sp, total - sp, err, sizeof(err));
        if (got < 0) { fprintf(stderr, "signal %llu: %s\n", (unsigned long long)i, err); exit(1); }
        c.sigs[i] = samples + sp;
        c.lens[i] = (uint32_t)got;
        sp += (size_t)got;
    }
    c.total = sp;
    c.meta_contig = 1;
    pod5_close(r);
    return c;
}
#endif
