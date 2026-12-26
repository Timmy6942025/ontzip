// Signal E: oracle segmentation stats + causal-oracle NLL.
// Build: clang -O3 -o analyze analyze.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}

typedef struct { uint32_t start, len; double mean, slope, sigma; } Dwell;

static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, Dwell *out, size_t cap) {
    size_t nd = 0;
    uint32_t start = 0;
    double sum = s[0]; uint32_t cnt = 1; int outn = 0;
    for (uint32_t i = 1; i < n; i++) {
        double mean = sum / cnt;
        double r = s[i] - mean;
        if (fabs(r) > k * sigma) {
            outn++;
            if (outn >= m) {
                uint32_t ns = i - outn + 1;
                if (nd < cap) out[nd++] = (Dwell){start, ns - start, sum/cnt, 0, 0};
                start = ns; sum = 0; cnt = 0;
                for (uint32_t j = ns; j <= i; j++) { sum += s[j]; cnt++; }
                outn = 0;
            }
        } else { outn = 0; sum += s[i]; cnt++; }
    }
    if (nd < cap) out[nd++] = (Dwell){start, n - start, sum/cnt, 0, 0};
    return nd;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 50;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    printf("reads=%llu samples=%zu\n", (unsigned long long)n_reads, total);
    // per-read robust sigma
    double *rsig = malloc(sizeof(double) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        // median |d2| via histogram
        static uint32_t hist[65536]; memset(hist, 0, sizeof(hist));
        uint32_t cnt = 0;
        for (uint32_t i = 2; i < n; i++) { int d = abs((int)s[i] - 2*(int)s[i-1] + (int)s[i-2]); if (d < 65536) { hist[d]++; cnt++; } }
        uint32_t acc = 0, med = 0;
        for (int i = 0; i < 65536; i++) { acc += hist[i]; if (acc >= cnt/2) { med = i; break; } }
        rsig[r] = med / 0.6745 / sqrt(6.0);
    }
    double smin=1e9,smax=0,smean=0; for (uint64_t r=0;r<n_reads;r++){ if(rsig[r]<smin)smin=rsig[r]; if(rsig[r]>smax)smax=rsig[r]; smean+=rsig[r]; }
    printf("per-read sigma: min %.2f mean %.2f max %.2f\n", smin, smean/n_reads, smax);
    // test segmentation variants
    double ks[] = {2.0, 2.5, 3.0};
    int ms[] = {1, 2, 3};
    for (int ki = 0; ki < 3; ki++) for (int mi = 0; mi < 3; mi++) {
        size_t nd = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            static Dwell dw[200000];
            nd += segment_read(sigs[r], lens[r], 12.8, ks[ki], ms[mi], dw, 200000);
        }
        printf("k=%.1f m=%d global_sigma=12.8 -> dwells=%zu rate=%.4f meanlen=%.2f\n", ks[ki], ms[mi], nd, (double)nd/total, (double)total/nd);
    }
    // use per-read sigma, k=2.0, m=2
    for (int mi = 0; mi < 3; mi++) {
        size_t nd = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            static Dwell dw[200000];
            nd += segment_read(sigs[r], lens[r], rsig[r], 2.0, ms[mi], dw, 200000);
        }
        printf("k=2.0 m=%d per-read sigma -> dwells=%zu rate=%.4f meanlen=%.2f\n", ms[mi], nd, (double)nd/total, (double)total/nd);
    }
    // Detailed stats with global sigma=12.8, k=2.0, m=2 (or whichever matches)
    static Dwell *all = NULL; size_t allcap = 0, alln = 0;
    // collect dwells for k=2.0, m=2, global 12.8
    {
        size_t cap = 9000000; all = malloc(sizeof(Dwell) * cap);
        for (uint64_t r = 0; r < n_reads; r++) {
            static Dwell dw[200000];
            size_t nd = segment_read(sigs[r], lens[r], 12.8, 2.0, 2, dw, 200000);
            for (size_t i = 0; i < nd && alln < cap; i++) {
                Dwell d = dw[i];
                // fit line within dwell
                double sx=0, sy=0, sxx=0, sxy=0; uint32_t L = d.len;
                for (uint32_t j = 0; j < L; j++) { double y = sigs[r][d.start+j]; sx += j; sy += y; sxx += (double)j*j; sxy += j*y; }
                double den = L*sxx - sx*sx;
                double slope = den > 0 ? (L*sxy - sx*sy)/den : 0;
                double intercept = (sy - slope*sx)/L;
                double ss = 0;
                for (uint32_t j = 0; j < L; j++) { double e = sigs[r][d.start+j] - (intercept + slope*j); ss += e*e; }
                d.mean = intercept + slope*(L-1)/2.0; d.slope = slope; d.sigma = L > 2 ? sqrt(ss/(L-2)) : 0;
                all[alln++] = d;
            }
        }
    }
    printf("collected dwells=%zu\n", alln);
    // length histogram
    uint64_t lh[65]; memset(lh, 0, sizeof(lh));
    for (size_t i = 0; i < alln; i++) { uint32_t L = all[i].len; lh[L < 64 ? L : 64]++; }
    printf("len hist: "); for (int i = 1; i <= 16; i++) printf("%d:%llu ", i, (unsigned long long)lh[i]); printf("... >=64:%llu\n", (unsigned long long)lh[64]);
    // slope stats for L>=16, L>=32
    for (int minL = 8; minL <= 32; minL *= 2) {
        double ssum=0, ssq=0, cnt=0;
        for (size_t i = 0; i < alln; i++) if (all[i].len >= (uint32_t)minL) { ssum += all[i].slope; ssq += all[i].slope*all[i].slope; cnt++; }
        printf("L>=%d: n=%.0f slope mean %.4f sd %.4f\n", minL, cnt, ssum/cnt, sqrt(ssq/cnt - (ssum/cnt)*(ssum/cnt)));
    }
    // sigma stats for L>=8
    {
        double q[4] = {0,0,0,0}; size_t cnt=0;
        // histogram of sigma*10
        uint64_t sh[1000]; memset(sh,0,sizeof(sh));
        for (size_t i = 0; i < alln; i++) if (all[i].len >= 8) { int b = (int)(all[i].sigma*10); if (b>=0 && b<1000) sh[b]++; cnt++; }
        uint64_t acc=0; int qi=0; double qs[4]={0.25,0.5,0.75,0.95};
        for (int b=0;b<1000;b++){ acc+=sh[b]; while(qi<4 && acc >= cnt*qs[qi]) { q[qi]=b/10.0; qi++; } }
        printf("L>=8 sigma p25=%.2f p50=%.2f p75=%.2f p95=%.2f (n=%zu)\n", q[0],q[1],q[2],q[3],cnt);
    }
    // step jump distribution: difference between consecutive dwell means
    {
        double *jumps = malloc(sizeof(double) * alln); size_t nj = 0;
        // need per-read boundaries; approximate by scanning all dwells in order (reads concatenated) - skip boundary jumps
        for (size_t i = 1; i < alln; i++) {
            if (all[i].start == 0) continue;
            jumps[nj++] = all[i].mean - all[i-1].mean;
        }
        // entropy of rounded |jump| and jump
        static uint32_t hist[131072]; memset(hist,0,sizeof(hist));
        for (size_t i = 0; i < nj; i++) { int v = (int)llround(jumps[i]) + 65536; if (v>=0 && v<131072) hist[v]++; }
        double h = 0; for (int i=0;i<131072;i++) if (hist[i]) { double p=(double)hist[i]/nj; h -= p*log2(p); }
        double asum=0, asq=0; for (size_t i=0;i<nj;i++){ double a=fabs(jumps[i]); asum+=a; asq+=a*a; }
        printf("jumps n=%zu H0=%.3f mean|j|=%.2f rms=%.2f\n", nj, h, asum/nj, sqrt(asq/nj));
        free(jumps);
    }
    return 0;
}
