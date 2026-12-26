#include "../src/ffi/pod5_reader.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t rd_u64(const uint8_t *p) {
    return (uint64_t)rd_u32(p) | ((uint64_t)rd_u32(p + 4) << 32);
}

static int cmd_info(const char *path) {
    char err[256] = {0};
    pod5_reader *r = pod5_open(path, err, sizeof(err));
    if (!r) {
        fprintf(stderr, "pod5_open: %s\n", err);
        return 1;
    }
    struct stat st;
    stat(path, &st);
    printf("file=%s size=%lld reads=%llu samples=%llu raw_bytes=%llu\n", path,
           (long long)st.st_size, (unsigned long long)pod5_num_reads(r),
           (unsigned long long)pod5_num_samples(r),
           (unsigned long long)(pod5_num_samples(r) * 2));
    pod5_read_meta m;
    if (pod5_num_reads(r) > 0 && pod5_read_meta_at(r, 0, &m, err, sizeof(err)) == 0) {
        printf("read0 channel=%u well=%u pore_type=%u end_reason=%u forced=%u "
               "read_number=%d start_sample=%lld offset=%.9g scale=%.9g "
               "median_before=%.9g n_samples=%u signal_rows=%u\n",
               m.channel, m.well, m.pore_type, m.end_reason, m.forced, m.read_number,
               (long long)m.start_sample, m.offset, m.scale, m.median_before,
               m.n_samples, m.signal_rows);
    }
    pod5_close(r);
    return 0;
}

static int cmd_vbz_bench(const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "open %s: %s\n", path, strerror(errno));
        return 1;
    }
    struct stat st;
    fstat(fd, &st);
    size_t size = (size_t)st.st_size;
    const uint8_t *data = (const uint8_t *)mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) {
        fprintf(stderr, "mmap: %s\n", strerror(errno));
        close(fd);
        return 1;
    }
    if (size < 16 || memcmp(data, "ONTR", 4) != 0 || rd_u32(data + 4) != 1) {
        fprintf(stderr, "not an ONTR v1 file\n");
        munmap((void *)data, size);
        close(fd);
        return 1;
    }
    uint64_t n_reads = rd_u64(data + 8);
    size_t max_n = 0;
    size_t pos = 16;
    for (uint64_t i = 0; i < n_reads; i++) {
        if (pos + 54 > size) {
            fprintf(stderr, "truncated ONTR metadata\n");
            munmap((void *)data, size);
            close(fd);
            return 1;
        }
        uint32_t n = rd_u32(data + pos + 50);
        if (n > max_n) max_n = n;
        pos += 54 + (size_t)n * 2;
        if (pos > size) {
            fprintf(stderr, "truncated ONTR signal\n");
            munmap((void *)data, size);
            close(fd);
            return 1;
        }
    }
    size_t scratch_cap = (max_n + 7) / 8 + 2 * max_n;
    uint8_t *scratch = (uint8_t *)malloc(scratch_cap ? scratch_cap : 1);
    size_t out_cap = vbz_compress_bound(max_n);
    uint8_t *out = (uint8_t *)malloc(out_cap ? out_cap : 1);
    int16_t *dec = (int16_t *)malloc((max_n ? max_n : 1) * sizeof(int16_t));
    if (!scratch || !out || !dec) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    uint64_t total_samples = 0, total_bytes = 0;
    int roundtrip_ok = 1;
    double t0 = now_sec();
    pos = 16;
    for (uint64_t i = 0; i < n_reads; i++) {
        uint32_t n = rd_u32(data + pos + 50);
        const int16_t *sig = (const int16_t *)(data + pos + 54);
        int64_t c = vbz_compress_into(sig, n, out, out_cap, scratch, scratch_cap);
        if (c < 0) {
            fprintf(stderr, "vbz_compress failed at read %llu\n", (unsigned long long)i);
            return 1;
        }
        total_bytes += (uint64_t)c;
        total_samples += n;
        pos += 54 + (size_t)n * 2;
    }
    double t1 = now_sec();
    pos = 16;
    for (uint64_t i = 0; i < n_reads; i++) {
        uint32_t n = rd_u32(data + pos + 50);
        const int16_t *sig = (const int16_t *)(data + pos + 54);
        int64_t c = vbz_compress_into(sig, n, out, out_cap, scratch, scratch_cap);
        if (c < 0) return 1;
        int64_t d = vbz_decompress(out, (size_t)c, dec, n);
        if (d != (int64_t)n || (n > 0 && memcmp(dec, sig, (size_t)n * 2) != 0)) {
            roundtrip_ok = 0;
            fprintf(stderr, "roundtrip mismatch at read %llu\n", (unsigned long long)i);
            break;
        }
        pos += 54 + (size_t)n * 2;
    }
    double t2 = now_sec();
    double raw_bytes = (double)total_samples * 2.0;
    double enc_mb_s = raw_bytes / (t1 - t0) / 1e6;
    double dec_mb_s = raw_bytes / (t2 - t1) / 1e6;
    printf("reads=%llu samples=%llu raw_bytes=%.0f vbz_bytes=%llu "
           "bytes_per_sample=%.4f bits_per_sample=%.3f ratio=%.3fx "
           "enc_mb_s=%.1f dec_mb_s=%.1f roundtrip=%s\n",
           (unsigned long long)n_reads, (unsigned long long)total_samples, raw_bytes,
           (unsigned long long)total_bytes,
           total_samples ? (double)total_bytes / (double)total_samples : 0.0,
           total_samples ? (double)total_bytes * 8.0 / (double)total_samples : 0.0,
           total_bytes ? raw_bytes / (double)total_bytes : 0.0, enc_mb_s, dec_mb_s,
           roundtrip_ok ? "ok" : "FAIL");
    free(scratch);
    free(out);
    free(dec);
    munmap((void *)data, size);
    close(fd);
    return roundtrip_ok ? 0 : 1;
}

static int cmd_vbz_roundtrip(const char *path, uint64_t stride, uint64_t limit) {
    char err[256] = {0};
    pod5_reader *r = pod5_open(path, err, sizeof(err));
    if (!r) {
        fprintf(stderr, "pod5_open: %s\n", err);
        return 1;
    }
    uint64_t total = pod5_num_reads(r);
    uint64_t selected = (total + stride - 1) / stride;
    if (limit > 0 && limit < selected) selected = limit;
    size_t max_n = 0;
    for (uint64_t k = 0; k < selected; k++) {
        pod5_read_meta m;
        if (pod5_read_meta_at(r, k * stride, &m, err, sizeof(err)) != 0) {
            fprintf(stderr, "meta: %s\n", err);
            pod5_close(r);
            return 1;
        }
        if (m.n_samples > max_n) max_n = m.n_samples;
    }
    int16_t *sig = (int16_t *)malloc((max_n ? max_n : 1) * sizeof(int16_t));
    int16_t *dec = (int16_t *)malloc((max_n ? max_n : 1) * sizeof(int16_t));
    size_t scratch_cap = (max_n + 7) / 8 + 2 * max_n;
    uint8_t *scratch = (uint8_t *)malloc(scratch_cap ? scratch_cap : 1);
    size_t out_cap = vbz_compress_bound(max_n);
    uint8_t *out = (uint8_t *)malloc(out_cap ? out_cap : 1);
    if (!sig || !dec || !scratch || !out) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    uint64_t total_samples = 0, total_bytes = 0;
    int roundtrip_ok = 1;
    double t0 = now_sec();
    for (uint64_t k = 0; k < selected; k++) {
        uint64_t idx = k * stride;
        pod5_read_meta m;
        if (pod5_read_meta_at(r, idx, &m, err, sizeof(err)) != 0) {
            fprintf(stderr, "meta: %s\n", err);
            return 1;
        }
        int64_t n = pod5_read_signal_at(r, idx, sig, max_n, err, sizeof(err));
        if (n < 0) {
            fprintf(stderr, "signal: %s\n", err);
            return 1;
        }
        int64_t c = vbz_compress_into(sig, (size_t)n, out, out_cap, scratch, scratch_cap);
        if (c < 0) {
            fprintf(stderr, "vbz_compress failed at read %llu\n", (unsigned long long)idx);
            return 1;
        }
        total_bytes += (uint64_t)c;
        total_samples += (uint64_t)n;
        int64_t d = vbz_decompress(out, (size_t)c, dec, (size_t)n);
        if (d != n || (n > 0 && memcmp(dec, sig, (size_t)n * 2) != 0)) {
            roundtrip_ok = 0;
            fprintf(stderr, "roundtrip mismatch at read %llu\n", (unsigned long long)idx);
            break;
        }
    }
    double t1 = now_sec();
    double raw_bytes = (double)total_samples * 2.0;
    printf("reads=%llu samples=%llu raw_bytes=%.0f vbz_bytes=%llu "
           "bytes_per_sample=%.4f bits_per_sample=%.3f ratio=%.3fx "
           "enc_mb_s=%.1f roundtrip=%s\n",
           (unsigned long long)selected, (unsigned long long)total_samples, raw_bytes,
           (unsigned long long)total_bytes,
           total_samples ? (double)total_bytes / (double)total_samples : 0.0,
           total_samples ? (double)total_bytes * 8.0 / (double)total_samples : 0.0,
           total_bytes ? raw_bytes / (double)total_bytes : 0.0,
           raw_bytes / (t1 - t0) / 1e6, roundtrip_ok ? "ok" : "FAIL");
    free(sig);
    free(dec);
    free(scratch);
    free(out);
    pod5_close(r);
    return roundtrip_ok ? 0 : 1;
}

static void usage(const char *argv0) {
    fprintf(stderr,
            "usage: %s <in.pod5> <out.ontr> [--stride N] [--limit N]\n"
            "       %s --info <in.pod5>\n"
            "       %s --vbz-bench <in.ontr>\n"
            "       %s --vbz-roundtrip <in.pod5> [--stride N] [--limit N]\n",
            argv0, argv0, argv0, argv0);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        usage(argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "--info") == 0 && argc >= 3) return cmd_info(argv[2]);
    if (strcmp(argv[1], "--vbz-bench") == 0 && argc >= 3) return cmd_vbz_bench(argv[2]);
    if (strcmp(argv[1], "--vbz-roundtrip") == 0 && argc >= 3) {
        uint64_t stride = 1, limit = 0;
        for (int i = 3; i < argc; i++) {
            if (strcmp(argv[i], "--stride") == 0 && i + 1 < argc) {
                stride = strtoull(argv[++i], NULL, 10);
            } else if (strcmp(argv[i], "--limit") == 0 && i + 1 < argc) {
                limit = strtoull(argv[++i], NULL, 10);
            }
        }
        return cmd_vbz_roundtrip(argv[2], stride, limit);
    }
    if (argc < 3) {
        usage(argv[0]);
        return 2;
    }
    const char *in_path = argv[1];
    const char *out_path = argv[2];
    uint64_t stride = 1, limit = 0;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--stride") == 0 && i + 1 < argc) {
            stride = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--limit") == 0 && i + 1 < argc) {
            limit = strtoull(argv[++i], NULL, 10);
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            usage(argv[0]);
            return 2;
        }
    }
    char err[256] = {0};
    double t0 = now_sec();
    int64_t n = pod5_to_ontr(in_path, out_path, stride, limit, err, sizeof(err));
    if (n < 0) {
        fprintf(stderr, "pod5_to_ontr: %s\n", err);
        return 1;
    }
    double dt = now_sec() - t0;
    printf("reads=%lld elapsed=%.3fs\n", (long long)n, dt);
    return 0;
}
