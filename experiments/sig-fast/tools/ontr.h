// Minimal ONTR v1 reader for analysis tools (little-endian).
#ifndef ONTR_H
#define ONTR_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    const uint8_t *meta;   // 54 bytes: 16 id + 34 fields + 4 n_samples
    const int16_t *samples;
    uint32_t n;
} OntrRead;

typedef struct {
    uint8_t *buf;
    size_t len;
    uint64_t n_reads;
    OntrRead *reads;
    size_t total_samples;
} Ontr;

static inline uint8_t *ontr_read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n);
    if (!b) { fprintf(stderr, "oom\n"); exit(1); }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "short read\n"); exit(1); }
    fclose(f);
    *out_len = (size_t)n;
    return b;
}

static inline Ontr ontr_load(const char *path) {
    Ontr o;
    memset(&o, 0, sizeof(o));
    o.buf = ontr_read_file(path, &o.len);
    if (o.len < 16 || memcmp(o.buf, "ONTR", 4) != 0) { fprintf(stderr, "bad ONTR magic\n"); exit(1); }
    uint32_t ver;
    memcpy(&ver, o.buf + 4, 4);
    if (ver != 1) { fprintf(stderr, "bad ONTR version %u\n", ver); exit(1); }
    memcpy(&o.n_reads, o.buf + 8, 8);
    o.reads = calloc((size_t)o.n_reads, sizeof(OntrRead));
    size_t pos = 16;
    for (uint64_t r = 0; r < o.n_reads; r++) {
        if (pos + 54 > o.len) { fprintf(stderr, "truncated ONTR\n"); exit(1); }
        uint32_t ns;
        memcpy(&ns, o.buf + pos + 50, 4);
        o.reads[r].meta = o.buf + pos;
        o.reads[r].n = ns;
        o.reads[r].samples = (const int16_t *)(o.buf + pos + 54);
        pos += 54 + (size_t)ns * 2;
        o.total_samples += ns;
    }
    return o;
}

static inline void ontr_free(Ontr *o) {
    free(o->reads);
    free(o->buf);
}

#endif
