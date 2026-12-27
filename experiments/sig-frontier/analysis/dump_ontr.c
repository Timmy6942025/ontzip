// Dump a POD5 file to ONTR (per-read concatenated signal) for fast experiments.
#include "common.h"
#include "pod5_reader.h"

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s in.pod5 out.ontr [stride]\n", argv[0]); return 1; }
    uint64_t stride = argc > 3 ? strtoull(argv[3], NULL, 10) : 1;
    char err[256] = {0};
    pod5_reader *r = pod5_open(argv[1], err, sizeof(err));
    if (!r) { fprintf(stderr, "pod5_open: %s\n", err); return 1; }
    uint64_t total = pod5_num_reads(r);
    uint64_t sel = (total + stride - 1) / stride;
    uint64_t maxs = 0;
    for (uint64_t k = 0; k < sel; k++) {
        pod5_read_meta m;
        if (pod5_read_meta_at(r, k * stride, &m, err, sizeof(err)) != 0) { fprintf(stderr, "meta: %s\n", err); return 1; }
        if (m.n_samples > maxs) maxs = m.n_samples;
    }
    int16_t *buf = malloc((size_t)maxs * 2 + 2);
    FILE *f = fopen(argv[2], "wb");
    if (!f) { perror(argv[2]); return 1; }
    uint8_t hdr[16];
    memcpy(hdr, "ONTR", 4);
    uint32_t ver = 1; memcpy(hdr + 4, &ver, 4);
    memcpy(hdr + 8, &sel, 8);
    fwrite(hdr, 1, 16, f);
    uint64_t tot = 0;
    for (uint64_t k = 0; k < sel; k++) {
        pod5_read_meta m;
        if (pod5_read_meta_at(r, k * stride, &m, err, sizeof(err)) != 0) { fprintf(stderr, "meta: %s\n", err); return 1; }
        int64_t got = pod5_read_signal_at(r, k * stride, buf, maxs, err, sizeof(err));
        if (got < 0) { fprintf(stderr, "sig: %s\n", err); return 1; }
        uint8_t meta[54];
        memcpy(meta, m.read_id, 16);
        memcpy(meta + 16, &m.channel, 2);
        meta[18] = m.well; meta[19] = m.pore_type; meta[20] = m.end_reason; meta[21] = m.forced;
        memcpy(meta + 22, &m.read_number, 4);
        memcpy(meta + 26, &m.start_sample, 8);
        memcpy(meta + 34, &m.offset, 4);
        memcpy(meta + 38, &m.scale, 4);
        memcpy(meta + 42, &m.median_before, 4);
        float zero = 0.0f; memcpy(meta + 46, &zero, 4);
        uint32_t ns = (uint32_t)got; memcpy(meta + 50, &ns, 4);
        fwrite(meta, 1, 54, f);
        fwrite(buf, 2, (size_t)got, f);
        tot += (uint64_t)got;
    }
    fclose(f);
    pod5_close(r);
    free(buf);
    fprintf(stderr, "wrote %s reads=%llu samples=%llu\n", argv[2], (unsigned long long)sel, (unsigned long long)tot);
    return 0;
}
