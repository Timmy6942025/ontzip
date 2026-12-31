/* Minimal LZMA_Alone CLI using the vendored LZMA SDK wrapper (src/ffi/sf_lzma.c).
 * Build: clang -O2 -I<repo>/src/ffi -I<repo>/third_party/lzma-sdk -o lzc lzc.c <repo>/src/ffi/sf_lzma.c
 *        (the same binary handles 'c' and 'd'; lzd is a copy/symlink of lzc)
 * Usage: lzc c [file|-]   |  lzc d [file|-]   (dict = next_pow2(n) clamped to [4096, 16 MiB],
 *        lc=3 lp=0 pb=2 fb=273 bt4 mc=0 — the Wave 8D ONTC block LZMA parameters). */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

int sf_lzma_alone_compress_ex(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len,
                              uint32_t dict_size, int lc, int lp, int pb, int fb, int bt_mode, int mc);
int sf_lzma_alone_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    int mode = argv[1][0];
    const char *path = argc > 2 ? argv[2] : "-";
    FILE *f = strcmp(path, "-") == 0 ? stdin : fopen(path, "rb");
    if (!f) return 2;
    size_t cap = 1 << 20, n = 0;
    uint8_t *src = malloc(cap);
    for (;;) {
        if (n == cap) { cap *= 2; src = realloc(src, cap); }
        size_t r = fread(src + n, 1, cap - n, f);
        if (r == 0) break;
        n += r;
    }
    if (f != stdin) fclose(f);
    if (mode == 'c') {
        uint32_t dict = 4096;
        while ((uint64_t)dict < (uint64_t)n && dict < (1u << 24)) dict <<= 1;
        size_t cap2 = n + (n >> 4) + 65536;
        uint8_t *dst = malloc(cap2);
        size_t out = 0;
        double t0 = now();
        int rc = sf_lzma_alone_compress_ex(src, n, dst, cap2, &out, dict, 3, 0, 2, 273, 1, 0);
        double dt = now() - t0;
        if (rc != 0) { fprintf(stderr, "compress failed\n"); return 1; }
        if (argc > 3 && strcmp(argv[3], "-v") == 0) fprintf(stderr, "in=%zu out=%zu dict=%u time=%.3f\n", n, out, dict, dt);
        fwrite(dst, 1, out, stdout);
        return 0;
    } else {
        if (n < 13) return 1;
        uint64_t out_n = 0;
        for (int i = 0; i < 8; i++) out_n |= (uint64_t)src[5 + i] << (8 * i);
        uint8_t *dst = malloc(out_n);
        double t0 = now();
        int rc = sf_lzma_alone_decompress(src, n, dst, out_n);
        double dt = now() - t0;
        if (rc != 0) { fprintf(stderr, "decompress failed\n"); return 1; }
        if (argc > 3 && strcmp(argv[3], "-v") == 0) fprintf(stderr, "in=%zu out=%llu time=%.3f\n", n, (unsigned long long)out_n, dt);
        fwrite(dst, 1, out_n, stdout);
        return 0;
    }
}
