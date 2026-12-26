#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#define NB 16384
static uint64_t rice_bits_chunk(const uint32_t *hist, int maxbin, int *best_k) {
    uint64_t best = ~0ULL; int bk = 0;
    for (int k = 0; k <= 16; k++) {
        uint64_t bits = 0;
        for (int u = 0; u <= maxbin; u++) {
            uint32_t c = hist[u];
            if (!c) continue;
            uint32_t q = (uint32_t)u >> k;
            if (q >= 32) bits += (uint64_t)c * (32 + 1 + 17);
            else bits += (uint64_t)c * (q + 1 + k);
        }
        if (bits < best) { best = bits; bk = k; }
    }
    *best_k = bk;
    return best;
}
int main(){
  uint32_t *h = calloc(NB,4);
  for(int i=0;i<1000;i++) h[10]++;
  int k; uint64_t b = rice_bits_chunk(h, 10, &k);
  printf("all10: bits=%llu k=%d\n",(unsigned long long)b,k);
  memset(h,0,NB*4);
  for(int i=0;i<500;i++) h[5]++;
  for(int i=0;i<500;i++) h[200]++;
  b = rice_bits_chunk(h, 200, &k);
  printf("mix: bits=%llu k=%d\n",(unsigned long long)b,k);
  return 0;
}
