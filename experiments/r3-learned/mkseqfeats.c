#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *s;
static int32_t *lens, *chs;
static int nreads;
static int64_t N;

int main() {
    FILE *f;
    f = fopen("s.bin","rb"); fseek(f,0,SEEK_END); N = ftell(f); fseek(f,0,SEEK_SET);
    s = malloc(N); fread(s,1,N,f); fclose(f);
    f = fopen("lens.bin","rb"); fseek(f,0,SEEK_END); nreads = ftell(f)/4; fseek(f,0,SEEK_SET);
    lens = malloc(nreads*4); fread(lens,4,nreads,f); fclose(f);
    f = fopen("chs.bin","rb"); chs = malloc(nreads*4); fread(chs,4,nreads,f); fclose(f);
    fprintf(stderr,"N=%lld nreads=%d\n",(long long)N,nreads);

    uint8_t *b1 = malloc(N*16); // 16 features per pos
    uint16_t *k4 = malloc(N*2), *k6 = malloc(N*2);
    uint32_t *k8 = malloc(N*4), *k10 = malloc(N*4), *k12 = malloc(N*4);
    uint8_t *hpp = malloc(N), *gc16 = malloc(N), *posb = malloc(N), *lenb = malloc(N), *chb = malloc(N);
    uint8_t *mlenb = malloc(N), *mpred = malloc(N), *mdist = malloc(N), *mlex = malloc(N);

    // match model state (like SMix)
    uint32_t *table = calloc(1u<<22, 4);
    uint8_t *hist = malloc(N);
    int64_t hlen = 0;
    int64_t off = 0;
    for (int r = 0; r < nreads; r++) {
        int64_t L = lens[r], a = off, b = off + L;
        int64_t mpos = 0, mlen = 0;
        uint32_t hctx = 0;
        int64_t rlen = 0;
        int lb = (int)log2((double)L); if (lb > 20) lb = 20;
        int cb = chs[r] >> 5; if (cb > 15) cb = 15;
        for (int64_t t = a; t < b; t++) {
            int64_t i = t - a;
            // b1..b16
            for (int k = 1; k <= 16; k++) {
                b1[(t)*16 + (k-1)] = (i >= k) ? s[t-k] : 4;
            }
            // k-mers ending at t-1
            int ok4 = (i >= 4), ok6 = (i >= 6), ok8 = (i >= 8), ok10 = (i >= 10), ok12 = (i >= 12);
            uint32_t c4=0,c6=0,c8=0,c10=0,c12=0;
            if (ok4) { for (int k=4;k>=1;k--) c4 = c4*4 + s[t-k]; }
            if (ok6) { for (int k=6;k>=1;k--) c6 = c6*4 + s[t-k]; }
            if (ok8) { for (int k=8;k>=1;k--) c8 = c8*4 + s[t-k]; }
            if (ok10) { for (int k=10;k>=1;k--) c10 = c10*4 + s[t-k]; }
            if (ok12) { for (int k=12;k>=1;k--) c12 = c12*4 + s[t-k]; }
            k4[t] = ok4 ? (uint16_t)c4 : 256;
            k6[t] = ok6 ? (uint16_t)c6 : 4096;
            k8[t] = ok8 ? c8 : 65536;
            k10[t] = ok10 ? (uint32_t)(((uint64_t)c10 * 2654435761ULL) >> 16) & 65535 : 65536;
            k12[t] = ok12 ? (uint32_t)(((uint64_t)c12 * 2654435761ULL) >> 16) & 131071 : 131072;
            // hp_prev: run length of same base ending at t-1
            int hp = 0;
            if (i >= 1) { hp = 1; while (i - 1 - hp >= 0 && s[t-1-hp] == s[t-1]) hp++; }
            if (hp > 15) hp = 15;
            hpp[t] = (uint8_t)hp;
            // gc16: GC count in s[t-16..t-1]
            int gc = 0;
            for (int k=1;k<=16;k++) if (i >= k) { int bb = s[t-k]; if (bb==1||bb==2) gc++; }
            gc16[t] = (uint8_t)gc;
            int pb = (i < 32) ? (int)i : 32 + ((int)log2((double)i) < 8 ? (int)log2((double)i) : 8);
            posb[t] = (uint8_t)pb;
            lenb[t] = (uint8_t)lb;
            chb[t] = (uint8_t)cb;
            // match features before coding
            int mlb = 0, mp = 4, md = 15, mex = 0;
            if (mlen >= 16 && mpos < hlen) {
                int bkt = (mlen <= 16) ? 0 : (mlen <= 20) ? 1 : (mlen <= 32) ? 2 : (mlen <= 64) ? 3 : 4;
                mlb = 1 + bkt;
                mp = hist[mpos];
                int64_t dist = hlen - mpos;
                int db = 0; while ((1LL << db) < dist && db < 15) db++;
                md = db;
                mex = (mlen > 31) ? 31 : (int)mlen;
            }
            mlenb[t] = (uint8_t)mlb; mpred[t] = (uint8_t)mp; mdist[t] = (uint8_t)md; mlex[t] = (uint8_t)mex;
            // update match model with sym = s[t]
            int sym = s[t];
            if (mlen >= 16) {
                if (hist[mpos] == sym) { mpos++; mlen++; }
                else { mlen = 0; mpos = 0; }
            }
            hist[hlen] = (uint8_t)sym;
            hctx = ((hctx << 2) | (uint32_t)sym) & 0xFFFFFFFFu;
            rlen++;
            uint32_t h = (uint32_t)(((uint64_t)hctx * 2654435761ULL) >> 32) & 0x3FFFFFu;
            int64_t p = table[h];
            if (mlen < 16 && rlen >= 16 && p >= 16 && p < hlen) {
                int ok = 1;
                for (int k = 0; k < 16; k++) if (hist[p-16+k] != hist[hlen-16+k]) { ok = 0; break; }
                if (ok) { mpos = p; mlen = 16; }
            }
            table[h] = (uint32_t)hlen;
            hlen++;
        }
        off = b;
    }
    #define SAVE(name, ptr, sz) do { FILE *o = fopen(name, "wb"); fwrite(ptr, sz, N, o); fclose(o); } while(0)
    SAVE("seqfeats/b1.bin", b1, 16);
    SAVE("seqfeats/k4.bin", k4, 2);
    SAVE("seqfeats/k6.bin", k6, 2);
    SAVE("seqfeats/k8.bin", k8, 4);
    SAVE("seqfeats/k10.bin", k10, 4);
    SAVE("seqfeats/k12.bin", k12, 4);
    SAVE("seqfeats/hpp.bin", hpp, 1);
    SAVE("seqfeats/gc16.bin", gc16, 1);
    SAVE("seqfeats/posb.bin", posb, 1);
    SAVE("seqfeats/lenb.bin", lenb, 1);
    SAVE("seqfeats/chb.bin", chb, 1);
    SAVE("seqfeats/mlenb.bin", mlenb, 1);
    SAVE("seqfeats/mpred.bin", mpred, 1);
    SAVE("seqfeats/mdist.bin", mdist, 1);
    SAVE("seqfeats/mlex.bin", mlex, 1);
    fprintf(stderr,"done\n");
    return 0;
}
