// Generate all 87 FEATS_SEQ3 feature arrays (.npy) for an arbitrary corpus,
// using the exact feature logic of the C codec (featstate.h).  Outputs are
// memory-mapped so RAM stays bounded for ~100M-position training sets.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "featstate.h"

static const char *FEAT_NAMES[87] = {
    "q1","q2","q3","q4","q5","q6","q7","q8","q9","q10","q11","q12",
    "d1","d2","d3",
    "m2","m4","m8","m16","m32","m64","m128","m256",
    "s8","s32","rm",
    "min8","max8","min16","max16","min32","max32",
    "vol8","vol16","c88_16","c88_64","d88",
    "tr1","tr2","tr3",
    "base","sp1","sn1","sp2","sn2","hp","hpn","k3","k5","k7","gc16",
    "posb","endb","posb2","endb2","relb","lenb","lenb2","qrun","chb","chb2","f64",
    "ema8","ema32","ema128","rstd","k5a","k7a","k5g","k7g","k9","hpl","hpnl",
    "sp3","sn3","sp4","sn4","sp5","sn5","hp_prev","gc8",
    "sp6","sn6","sp7","sn7","hp_prev2","gc4"
};
static const int FEAT_U16[87] = {
    0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0, 0,0,0,0,0,0,0,0, 0,0,0,
    0,0,0,0,0,0, 0,0,0,0,0, 0,0,0, 0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,1,0,0,
    0,0,0,0,0,0,0,0, 0,0,0,0,0,0
};

static void *npy_create(const char *path, size_t n, int itemsize) {
    char hdr[256];
    int hl = snprintf(hdr, sizeof(hdr), "{'descr': '<%s', 'fortran_order': False, 'shape': (%zu,), }",
                      itemsize == 1 ? "u1" : "u2", n);
    size_t total = 10 + (size_t)hl + 1;
    size_t pad = (64 - (total % 64)) % 64;
    hl += (int)pad;
    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) { perror(path); exit(1); }
    uint8_t pre[10];
    memcpy(pre, "\x93NUMPY", 6); pre[6] = 1; pre[7] = 0;
    pre[8] = (uint8_t)(hl & 0xFF); pre[9] = (uint8_t)((hl >> 8) & 0xFF);
    if (write(fd, pre, 10) != 10) { perror("write"); exit(1); }
    char hbuf[256]; memset(hbuf, ' ', sizeof(hbuf));
    int hlen0 = (int)strlen(hdr);
    memcpy(hbuf, hdr, (size_t)hlen0);
    hbuf[hl - 1] = '\n';
    if (write(fd, hbuf, (size_t)hl) != hl) { perror("write"); exit(1); }
    size_t data_off = 10 + (size_t)hl;
    size_t bytes = n * (size_t)itemsize;
    if (ftruncate(fd, (off_t)(data_off + bytes)) != 0) { perror("ftruncate"); exit(1); }
    void *p = mmap(NULL, data_off + bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) { perror("mmap"); exit(1); }
    close(fd);
    return (uint8_t *)p + data_off;
}

static uint8_t *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t *)malloc((size_t)n);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { perror("fread"); exit(1); }
    fclose(f); *len = (size_t)n; return b;
}

int main(int argc, char **argv) {
    if (argc < 8) {
        fprintf(stderr, "usage: mkfeats_all <outdir> <q.bin> <s.bin> <lens.bin> <chs.bin> <K> <test_start>\n");
        return 1;
    }
    const char *outdir = argv[1];
    size_t qlen, slen, llen, clen;
    uint8_t *q = read_all(argv[2], &qlen);
    uint8_t *s = read_all(argv[3], &slen);
    int32_t *lens = (int32_t *)read_all(argv[4], &llen);
    int32_t *chs = (int32_t *)read_all(argv[5], &clen);
    int K = atoi(argv[6]);
    int test_start = atoi(argv[7]);
    int nreads = (int)(llen / 4);
    int64_t N = (int64_t)qlen;
    if ((int64_t)slen != N) { fprintf(stderr, "q/s length mismatch\n"); return 1; }
    int64_t sum = 0; for (int r = 0; r < nreads; r++) sum += lens[r];
    if (sum != N) { fprintf(stderr, "lens sum mismatch %lld vs %lld\n", (long long)sum, (long long)N); return 1; }
    fprintf(stderr, "N=%lld nreads=%d K=%d test_start=%d\n", (long long)N, nreads, K, test_start);

    // global k-mer means from training reads (r < test_start)
    static double gsum5[1025], gsum7[4097];
    static int64_t gcnt5[1025], gcnt7[4097];
    memset(gsum5, 0, sizeof(gsum5)); memset(gcnt5, 0, sizeof(gcnt5));
    memset(gsum7, 0, sizeof(gsum7)); memset(gcnt7, 0, sizeof(gcnt7));
    int64_t off = 0;
    for (int r = 0; r < nreads; r++) {
        int64_t L = lens[r], a = off, b = off + L;
        if (r < test_start) {
            for (int64_t t = a; t < b; t++) {
                int b2 = (t - 2 >= a) ? s[t - 2] : 4, b1 = (t - 1 >= a) ? s[t - 1] : 4;
                int c = s[t];
                int n1 = (t + 1 < b) ? s[t + 1] : 4, n2 = (t + 2 < b) ? s[t + 2] : 4;
                int k5 = (b2 < 4 && b1 < 4 && n1 < 4 && n2 < 4) ? ((((b2 * 4 + b1) * 4 + c) * 4 + n1) * 4 + n2) : 1024;
                int b3 = (t - 3 >= a) ? s[t - 3] : 4, n3 = (t + 3 < b) ? s[t + 3] : 4;
                int k7 = 4096;
                if (b3 < 4 && b2 < 4 && b1 < 4 && n1 < 4 && n2 < 4 && n3 < 4) {
                    uint32_t code = ((((((uint32_t)b3 * 4 + b2) * 4 + b1) * 4 + c) * 4 + n1) * 4 + n2) * 4 + n3;
                    k7 = (int)(((uint64_t)code * 2654435761ULL) >> 16) & 4095;
                }
                gsum5[k5] += q[t]; gcnt5[k5]++;
                gsum7[k7] += q[t]; gcnt7[k7]++;
            }
        }
        off = b;
    }
    float gmean5[1025], gmean7[4097];
    for (int i = 0; i < 1025; i++) gmean5[i] = gcnt5[i] ? (float)(gsum5[i] / gcnt5[i]) : 30.0f;
    for (int i = 0; i < 4097; i++) gmean7[i] = gcnt7[i] ? (float)(gsum7[i] / gcnt7[i]) : 30.0f;
    {
        char p[512];
        snprintf(p, sizeof(p), "%s/gmean5.bin", outdir);
        FILE *f = fopen(p, "wb"); fwrite(gmean5, 4, 1025, f); fclose(f);
        snprintf(p, sizeof(p), "%s/gmean7.bin", outdir);
        f = fopen(p, "wb"); fwrite(gmean7, 4, 4097, f); fclose(f);
    }

    void *arr[87];
    for (int f = 0; f < 87; f++) {
        char p[512];
        snprintf(p, sizeof(p), "%s/%s.npy", outdir, FEAT_NAMES[f]);
        arr[f] = npy_create(p, (size_t)N, FEAT_U16[f] ? 2 : 1);
    }
    uint8_t *qout = (uint8_t *)npy_create(({ static char p[512]; snprintf(p, sizeof(p), "%s/q.npy", outdir); p; }), (size_t)N, 1);
    int32_t *ridout = (int32_t *)npy_create(({ static char p[512]; snprintf(p, sizeof(p), "%s/read_id.npy", outdir); p; }), (size_t)N, 4);
    // fix read_id dtype: npy_create writes u2/u1 only; rewrite header for int32
    // (handled below by recreating with proper header)
    munmap(ridout, 0);
    {
        char p[512]; snprintf(p, sizeof(p), "%s/read_id.npy", outdir);
        char hdr[256];
        int hl = snprintf(hdr, sizeof(hdr), "{'descr': '<i4', 'fortran_order': False, 'shape': (%zu,), }", (size_t)N);
        size_t total = 10 + (size_t)hl + 1;
        size_t pad = (64 - (total % 64)) % 64;
        hl += (int)pad;
        int fd = open(p, O_RDWR | O_CREAT | O_TRUNC, 0644);
        uint8_t pre[10]; memcpy(pre, "\x93NUMPY", 6); pre[6] = 1; pre[7] = 0;
        pre[8] = (uint8_t)(hl & 0xFF); pre[9] = (uint8_t)((hl >> 8) & 0xFF);
        if (write(fd, pre, 10) != 10) { perror("write"); return 1; }
        char hbuf[256]; memset(hbuf, ' ', sizeof(hbuf));
        int hlen0 = (int)strlen(hdr);
        memcpy(hbuf, hdr, (size_t)hlen0);
        hbuf[hl - 1] = '\n';
        if (write(fd, hbuf, (size_t)hl) != hl) { perror("write"); return 1; }
        size_t data_off = 10 + (size_t)hl;
        if (ftruncate(fd, (off_t)(data_off + (size_t)N * 4)) != 0) { perror("ftruncate"); return 1; }
        void *p2 = mmap(NULL, data_off + (size_t)N * 4, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (p2 == MAP_FAILED) { perror("mmap"); return 1; }
        close(fd);
        ridout = (int32_t *)((uint8_t *)p2 + data_off);
    }

    FeatState st;
    uint16_t fv[NFEAT];
    int64_t global_last88 = -1000000;
    int64_t base_off = 0;
    uint8_t *sbuf = NULL; int sbuf_cap = 0;
    for (int r = 0; r < nreads; r++) {
        int L = lens[r];
        if (L > sbuf_cap) { sbuf_cap = L; sbuf = (uint8_t *)realloc(sbuf, (size_t)L); }
        memcpy(sbuf, s + base_off, (size_t)L);
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, chs[r], gmean5, gmean7, -l88, K);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            int64_t idx = base_off + t;
            for (int f = 0; f < 87; f++) {
                if (FEAT_U16[f]) ((uint16_t *)arr[f])[idx] = fv[f];
                else ((uint8_t *)arr[f])[idx] = (uint8_t)fv[f];
            }
            qout[idx] = q[idx];
            ridout[idx] = r;
            fs_update(&st, q[idx]);
        }
        if (st.last88 >= 0) global_last88 = base_off + st.last88;
        base_off += L;
        if ((r & 4095) == 0) fprintf(stderr, "read %d/%d\n", r, nreads);
    }
    for (int f = 0; f < 87; f++) msync(arr[f], (size_t)N * (FEAT_U16[f] ? 2 : 1), MS_SYNC);
    msync(qout, (size_t)N, MS_SYNC);
    msync(ridout, (size_t)N * 4, MS_SYNC);
    fprintf(stderr, "done\n");
    return 0;
}
