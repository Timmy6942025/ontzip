#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *q, *s;
static int32_t *lens;
static int nreads;
static int64_t N;

static inline int base_at(int64_t t, int64_t a, int64_t b) { return (t >= a && t < b) ? s[t] : 4; }

int main() {
    FILE *f;
    f = fopen("q.bin","rb"); fseek(f,0,SEEK_END); N = ftell(f); fseek(f,0,SEEK_SET);
    q = malloc(N); fread(q,1,N,f); fclose(f);
    f = fopen("s.bin","rb"); s = malloc(N); fread(s,1,N,f); fclose(f);
    f = fopen("lens.bin","rb"); fseek(f,0,SEEK_END); nreads = ftell(f)/4; fseek(f,0,SEEK_SET);
    lens = malloc(nreads*4); fread(lens,4,nreads,f); fclose(f);
    // outputs
    uint8_t *q13 = malloc(N*12);
    uint8_t *med8 = malloc(N), *med16 = malloc(N);
    uint8_t *m512 = malloc(N), *m1024 = malloc(N);
    uint8_t *k11 = malloc(N*2), *k13 = malloc(N*2);
    uint8_t *gc32 = malloc(N);
    uint8_t *rmin = malloc(N), *rmax = malloc(N);
    uint8_t *ddip = malloc(N), *clow = malloc(N), *chigh = malloc(N);
    uint8_t *k3a = malloc(N), *bha = malloc(N);
    uint8_t *tr0 = malloc(N), *tr4 = malloc(N);
    // global k3 and base-hp means from train reads
    static double gs3[64]; static int64_t gc3[64];
    static double gsbh[64*14]; static int64_t gcbh[64*14];
    memset(gs3,0,sizeof(gs3)); memset(gc3,0,sizeof(gc3));
    memset(gsbh,0,sizeof(gsbh)); memset(gcbh,0,sizeof(gcbh));
    int64_t off = 0;
    for (int r = 0; r < nreads; r++) {
        int64_t L = lens[r], a = off, b = off + L;
        if (r % 5 != 0) {
            for (int64_t t = a; t < b; t++) {
                int b1 = base_at(t-1,a,b), c = s[t], n1 = base_at(t+1,a,b);
                int k3 = (b1<4&&n1<4) ? ((b1*4+c)*4+n1) : 64;
                int hp = 1; while (t - hp >= a && s[t-hp] == c) hp++;
                int hb = hp <= 8 ? hp : (hp <= 12 ? 9 : (hp <= 20 ? 10 : (hp <= 40 ? 11 : (hp <= 80 ? 12 : 13))));
                int bh = c*14 + hb;
                gs3[k3] += q[t]; gc3[k3]++;
                gsbh[bh] += q[t]; gcbh[bh]++;
            }
        }
        off = b;
    }
    double gm3[65], gmbh[64*14];
    for (int i=0;i<65;i++) gm3[i] = gc3[i] ? gs3[i]/gc3[i] : 30.0;
    for (int i=0;i<64*14;i++) gmbh[i] = gcbh[i] ? gsbh[i]/gcbh[i] : 30.0;
    // per-read pass
    static double as3[65]; static int32_t ac3[65];
    static double asbh[64*14]; static int32_t acbh[64*14];
    off = 0;
    int64_t last_dip = -1000000;
    for (int r = 0; r < nreads; r++) {
        int64_t L = lens[r], a = off, b = off + L;
        memset(as3,0,sizeof(as3)); memset(ac3,0,sizeof(ac3));
        memset(asbh,0,sizeof(asbh)); memset(acbh,0,sizeof(acbh));
        int rmn = 255, rmx = -1;
        for (int64_t t = a; t < b; t++) {
            int64_t i = t - a;
            for (int k=1;k<=12;k++) q13[(t)*12 + (k-1)] = (i >= 13 + k - 1) ? q[t - (12 + k)] : 89;
            // median8/16 of available q[t-K..t-1]
            for (int K = 8; K <= 16; K += 8) {
                int n = (int)(i < K ? i : K);
                uint8_t tmp[16];
                for (int j=0;j<n;j++) tmp[j] = q[t-1-j];
                // insertion sort
                for (int x=1;x<n;x++){ uint8_t v=tmp[x]; int y=x-1; while(y>=0 && tmp[y]>v){tmp[y+1]=tmp[y];y--;} tmp[y+1]=v; }
                int med = (n == 0) ? 0 : (n & 1 ? tmp[n/2] : (tmp[n/2-1] + tmp[n/2]) / 2);
                if (K == 8) med8[t] = (uint8_t)med; else med16[t] = (uint8_t)med;
            }
            // m512, m1024
            for (int K = 512; K <= 1024; K += 512) {
                int n = (int)(i < K ? i : K);
                int64_t sm = 0;
                for (int j=0;j<n;j++) sm += q[t-1-j];
                double mean = n > 0 ? (double)sm / n : 0.0;
                int bb = (int)(mean * 0.5); if (bb > 44) bb = 44;
                if (K == 512) m512[t] = (uint8_t)bb; else m1024[t] = (uint8_t)bb;
            }
            // k11, k13
            for (int K = 11; K <= 13; K += 2) {
                int ok = (i >= K);
                uint32_t code = 0;
                if (ok) { for (int k=K;k>=1;k--) code = code*4 + s[t-k]; }
                int h = ok ? (int)(((uint64_t)code * 2654435761ULL) >> 16) & 32767 : 32768;
                if (K == 11) ((uint16_t*)k11)[t] = (uint16_t)h; else ((uint16_t*)k13)[t] = (uint16_t)h;
            }
            // gc32: s[max(t-16,0)..min(t+16,L)-1]
            int gc = 0;
            { int lo = i-16; if (lo<0) lo=0; int hi = i+16; if (hi>L) hi=L;
              for (int j=lo;j<hi;j++){ int bb=s[a+j]; if (bb==1||bb==2) gc++; } }
            gc32[t] = (uint8_t)gc;
            // rmin/rmax of q[0..t-1]
            rmin[t] = (i == 0) ? 89 : (uint8_t)rmn;
            rmax[t] = (i == 0) ? 0 : (uint8_t)rmx;
            // dist since last q<10 strictly before t
            int dd = (int)(t - last_dip); if (dd > 15) dd = 15; if (dd < 1) dd = 15;
            ddip[t] = (uint8_t)dd;
            // counts in last 16
            int cl = 0, ch = 0;
            for (int k=1;k<=16;k++) if (i >= k) { int v = q[t-k]; if (v < 10) cl++; if (v > 40) ch++; }
            clow[t] = (uint8_t)(cl > 15 ? 15 : cl);
            chigh[t] = (uint8_t)(ch > 15 ? 15 : ch);
            // k3a, bha
            int b1 = base_at(t-1,a,b), c = s[t], n1 = base_at(t+1,a,b);
            int k3 = (b1<4&&n1<4) ? ((b1*4+c)*4+n1) : 64;
            int hp = 1; while (t - hp >= a && s[t-hp] == c) hp++;
            int hb = hp <= 8 ? hp : (hp <= 12 ? 9 : (hp <= 20 ? 10 : (hp <= 40 ? 11 : (hp <= 80 ? 12 : 13))));
            int bh = c*14 + hb;
            double v3 = (as3[k3] + gm3[k3]*4.0) / (ac3[k3] + 4.0);
            double vbh = (asbh[bh] + gmbh[bh]*4.0) / (acbh[bh] + 4.0);
            int b3 = (int)(v3*0.5); if (b3>44) b3=44; if (b3<0) b3=0;
            int bbh = (int)(vbh*0.5); if (bbh>44) bbh=44; if (bbh<0) bbh=0;
            k3a[t] = (uint8_t)b3; bha[t] = (uint8_t)bbh;
            // tr0 = m2-m8, tr4 = m32-m128
            {
                int n2 = i<2?i:2; if(n2<1)n2=1; double s2=0; for(int j=0;j<n2;j++) s2+=q[t-1-j];
                int n8 = i<8?i:8; if(n8<1)n8=1; double s8=0; for(int j=0;j<n8;j++) s8+=q[t-1-j];
                float v = (float)(s2/n2 - s8/n8)*0.5f + 8.0f; if(v<0)v=0; if(v>16)v=16; tr0[t]=(uint8_t)(int)v;
                int n32 = i<32?i:32; if(n32<1)n32=1; double s32=0; for(int j=0;j<n32;j++) s32+=q[t-1-j];
                int n128 = i<128?i:128; if(n128<1)n128=1; double s128=0; for(int j=0;j<n128;j++) s128+=q[t-1-j];
                v = (float)(s32/n32 - s128/n128)*0.5f + 8.0f; if(v<0)v=0; if(v>16)v=16; tr4[t]=(uint8_t)(int)v;
            }
            // update state with q[t]
            int qt = q[t];
            if (qt < 10) last_dip = t;
            if (qt < rmn) rmn = qt;
            if (qt > rmx) rmx = qt;
            as3[k3] += qt; ac3[k3]++;
            asbh[bh] += qt; acbh[bh]++;
        }
        off = b;
    }
    #define SAVE(name, ptr, sz) do { FILE *o = fopen(name, "wb"); fwrite(ptr, sz, N, o); fclose(o); } while(0)
    SAVE("feats2_bin/q13.bin", q13, 12);
    SAVE("feats2_bin/med8.bin", med8, 1);
    SAVE("feats2_bin/med16.bin", med16, 1);
    SAVE("feats2_bin/m512.bin", m512, 1);
    SAVE("feats2_bin/m1024.bin", m1024, 1);
    SAVE("feats2_bin/k11.bin", k11, 2);
    SAVE("feats2_bin/k13.bin", k13, 2);
    SAVE("feats2_bin/gc32.bin", gc32, 1);
    SAVE("feats2_bin/rmin.bin", rmin, 1);
    SAVE("feats2_bin/rmax.bin", rmax, 1);
    SAVE("feats2_bin/ddip.bin", ddip, 1);
    SAVE("feats2_bin/clow.bin", clow, 1);
    SAVE("feats2_bin/chigh.bin", chigh, 1);
    SAVE("feats2_bin/k3a.bin", k3a, 1);
    SAVE("feats2_bin/bha.bin", bha, 1);
    SAVE("feats2_bin/tr0.bin", tr0, 1);
    SAVE("feats2_bin/tr4.bin", tr4, 1);
    fprintf(stderr, "done\n");
    return 0;
}
