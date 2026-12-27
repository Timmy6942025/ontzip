#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *q, *s;
static int32_t *lens;
static int nreads;
static int64_t N;

static inline int base_at(int64_t t, int64_t a, int64_t b) {
    return (t >= a && t < b) ? s[t] : 4;
}

int main(int argc, char **argv) {
    FILE *f;
    f = fopen("q.bin","rb"); fseek(f,0,SEEK_END); N = ftell(f); fseek(f,0,SEEK_SET);
    q = malloc(N); fread(q,1,N,f); fclose(f);
    f = fopen("s.bin","rb"); s = malloc(N); fread(s,1,N,f); fclose(f);
    f = fopen("lens.bin","rb"); fseek(f,0,SEEK_END); nreads = ftell(f)/4; fseek(f,0,SEEK_SET);
    lens = malloc(nreads*4); fread(lens,4,nreads,f); fclose(f);
    fprintf(stderr, "N=%lld nreads=%d\n", (long long)N, nreads);

    uint8_t *ema8 = malloc(N), *ema32 = malloc(N), *ema128 = malloc(N);
    uint8_t *rstd = malloc(N);
    uint8_t *k5a = malloc(N), *k7a = malloc(N);
    uint8_t *k5g = malloc(N), *k7g = malloc(N);
    uint16_t *k9 = malloc(N*2);
    uint8_t *hpl = malloc(N), *hpnl = malloc(N);

    // global kmer stats from train reads (read index % 5 != 0)
    static double gsum5[1025]; static int64_t gcnt5[1025];
    static double gsum7[4097]; static int64_t gcnt7[4097];
    memset(gsum5,0,sizeof(gsum5)); memset(gcnt5,0,sizeof(gcnt5));
    memset(gsum7,0,sizeof(gsum7)); memset(gcnt7,0,sizeof(gcnt7));
    int64_t off = 0;
    for (int r = 0; r < nreads; r++) {
        int64_t L = lens[r], a = off, b = off + L;
        if (r % 5 != 0) {
            for (int64_t t = a; t < b; t++) {
                int b2 = base_at(t-2,a,b), b1 = base_at(t-1,a,b), c = s[t], n1 = base_at(t+1,a,b), n2 = base_at(t+2,a,b);
                int k5 = (b2<4&&b1<4&&n1<4&&n2<4) ? ((((b2*4+b1)*4+c)*4+n1)*4+n2) : 1024;
                int b3 = base_at(t-3,a,b), n3 = base_at(t+3,a,b);
                int k7 = 4096;
                if (b3<4&&b2<4&&b1<4&&n1<4&&n2<4&&n3<4) {
                    uint32_t code = ((((((uint32_t)b3*4+b2)*4+b1)*4+c)*4+n1)*4+n2)*4+n3;
                    k7 = (int)(((uint64_t)code * 2654435761ULL) >> 16) & 4095;
                }
                gsum5[k5] += q[t]; gcnt5[k5]++;
                gsum7[k7] += q[t]; gcnt7[k7]++;
            }
        }
        off = b;
    }
    double gmean5[1025], gmean7[4097];
    for (int i=0;i<1025;i++) gmean5[i] = gcnt5[i] ? gsum5[i]/gcnt5[i] : 30.0;
    for (int i=0;i<4097;i++) gmean7[i] = gcnt7[i] ? gsum7[i]/gcnt7[i] : 30.0;

    // per-read adaptive tables
    static double asum5[1025]; static int32_t acnt5[1025];
    static double asum7[4097]; static int32_t acnt7[4097];
    off = 0;
    for (int r = 0; r < nreads; r++) {
        int64_t L = lens[r], a = off, b = off + L;
        memset(asum5,0,sizeof(asum5)); memset(acnt5,0,sizeof(acnt5));
        memset(asum7,0,sizeof(asum7)); memset(acnt7,0,sizeof(acnt7));
        double e8 = 30.0, e32 = 30.0, e128 = 30.0;
        double rsum = 0.0, rsq = 0.0;
        for (int64_t t = a; t < b; t++) {
            int64_t i = t - a;
            int b2 = base_at(t-2,a,b), b1 = base_at(t-1,a,b), c = s[t], n1 = base_at(t+1,a,b), n2 = base_at(t+2,a,b);
            int k5 = (b2<4&&b1<4&&n1<4&&n2<4) ? ((((b2*4+b1)*4+c)*4+n1)*4+n2) : 1024;
            int b3 = base_at(t-3,a,b), n3 = base_at(t+3,a,b);
            int k7 = 4096;
            if (b3<4&&b2<4&&b1<4&&n1<4&&n2<4&&n3<4) {
                uint32_t code = ((((((uint32_t)b3*4+b2)*4+b1)*4+c)*4+n1)*4+n2)*4+n3;
                k7 = (int)(((uint64_t)code * 2654435761ULL) >> 16) & 4095;
            }
            int b4 = base_at(t-4,a,b), n4 = base_at(t+4,a,b);
            int k9v = 16384;
            if (b4<4&&b3<4&&b2<4&&b1<4&&n1<4&&n2<4&&n3<4&&n4<4) {
                uint32_t code = b4; code = code*4+b3; code = code*4+b2; code = code*4+b1; code = code*4+c; code = code*4+n1; code = code*4+n2; code = code*4+n3; code = code*4+n4;
                k9v = (int)(((uint64_t)code * 2654435761ULL) >> 16) & 16383;
            }
            // features at t (causal)
            ema8[t] = (uint8_t)(e8*0.5); ema32[t] = (uint8_t)(e32*0.5); ema128[t] = (uint8_t)(e128*0.5);
            double var = (i > 0) ? (rsq/i - (rsum/i)*(rsum/i)) : 0.0;
            if (var < 0) var = 0;
            double sd = sqrt(var);
            int sdb = (int)(sd*0.5); if (sdb > 15) sdb = 15;
            rstd[t] = (uint8_t)sdb;
            double v5 = (asum5[k5] + gmean5[k5]*4.0) / (acnt5[k5] + 4.0);
            double v7 = (asum7[k7] + gmean7[k7]*4.0) / (acnt7[k7] + 4.0);
            int b5 = (int)(v5*0.5); if (b5>44) b5=44; if (b5<0) b5=0;
            int b7 = (int)(v7*0.5); if (b7>44) b7=44; if (b7<0) b7=0;
            k5a[t] = (uint8_t)b5; k7a[t] = (uint8_t)b7;
            int g5 = (int)(gmean5[k5]*0.5); if (g5>44) g5=44;
            int g7 = (int)(gmean7[k7]*0.5); if (g7>44) g7=44;
            k5g[t] = (uint8_t)g5; k7g[t] = (uint8_t)g7;
            k9[t] = (uint16_t)k9v;
            // homopolymer run ending at t
            int hp = 1;
            while (t - hp >= a && s[t-hp] == c) hp++;
            int hpn = 0;
            while (t + 1 + hpn < b && s[t+1+hpn] == c) hpn++;
            int hplb = hp <= 8 ? hp : (hp <= 12 ? 9 : (hp <= 20 ? 10 : (hp <= 40 ? 11 : (hp <= 80 ? 12 : 13))));
            int hpnb = hpn <= 8 ? hpn : (hpn <= 12 ? 9 : (hpn <= 20 ? 10 : (hpn <= 40 ? 11 : (hpn <= 80 ? 12 : 13))));
            hpl[t] = (uint8_t)hplb; hpnl[t] = (uint8_t)hpnb;
            // update state with q[t]
            double qt = q[t];
            e8 += (qt - e8) / 8.0; e32 += (qt - e32) / 32.0; e128 += (qt - e128) / 128.0;
            rsum += qt; rsq += qt*qt;
            asum5[k5] += qt; acnt5[k5]++;
            asum7[k7] += qt; acnt7[k7]++;
        }
        off = b;
    }
    #define SAVE(name, ptr, sz) do { FILE *o = fopen(name, "wb"); fwrite(ptr, sz, N, o); fclose(o); } while(0)
    SAVE("feats_bin/ema8.bin", ema8, 1);
    SAVE("feats_bin/ema32.bin", ema32, 1);
    SAVE("feats_bin/ema128.bin", ema128, 1);
    SAVE("feats_bin/rstd.bin", rstd, 1);
    SAVE("feats_bin/k5a.bin", k5a, 1);
    SAVE("feats_bin/k7a.bin", k7a, 1);
    SAVE("feats_bin/k5g.bin", k5g, 1);
    SAVE("feats_bin/k7g.bin", k7g, 1);
    SAVE("feats_bin/k9.bin", k9, 2);
    SAVE("feats_bin/hpl.bin", hpl, 1);
    SAVE("feats_bin/hpnl.bin", hpnl, 1);
    { FILE *o = fopen("gmean5.bin","wb"); float tmp[1025]; for(int i=0;i<1025;i++) tmp[i]=(float)gmean5[i]; fwrite(tmp,4,1025,o); fclose(o); }
    { FILE *o = fopen("gmean7.bin","wb"); float tmp[4097]; for(int i=0;i<4097;i++) tmp[i]=(float)gmean7[i]; fwrite(tmp,4,4097,o); fclose(o); }
    fprintf(stderr, "done\n");
    return 0;
}
