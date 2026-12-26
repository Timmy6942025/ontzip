#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
typedef struct { uint16_t p; uint16_t c; } M;
static uint16_t recip_tab[1026];
static void init_recip(int limit) { for (int i = 0; i <= limit; i++) recip_tab[i] = (uint16_t)(65536 / (i + 2)); }
static inline void m_update(M *m, int b, int limit) {
    int p = m->p; if (p < 1) p = 1; if (p > 4095) p = 4095;
    int target = b ? 4096 : 0;
    int c = m->c;
    int np = p + ((((target - p) * (int)recip_tab[c]) + 32768) >> 16);
    if (np < 1) np = 1; if (np > 4095) np = 4095;
    m->p = (uint16_t)np;
    if (c < limit) m->c = (uint16_t)(c + 1);
}
int main() {
    init_recip(1024);
    // test: alternating bits 0,1,0,1... with one model
    M m = {2048, 0};
    double cost = 0;
    for (int i = 0; i < 1000; i++) {
        int b = i & 1;
        int p = m.p;
        cost -= log2(b ? (double)p / 4096.0 : 1.0 - (double)p / 4096.0);
        m_update(&m, b, 1024);
    }
    printf("alternating cost per bit %.4f (expect ~1.0)\n", cost / 1000);
    // test: all ones
    m.p = 2048; m.c = 0; cost = 0;
    for (int i = 0; i < 1000; i++) {
        int b = 1; int p = m.p;
        cost -= log2((double)p / 4096.0);
        m_update(&m, b, 1024);
    }
    printf("all-ones cost per bit %.4f (expect ~0.01)\n", cost / 1000);
    // test: random bits with p=0.1
    m.p = 2048; m.c = 0; cost = 0; uint64_t seed = 1;
    for (int i = 0; i < 100000; i++) {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        int b = ((seed >> 33) % 10) == 0;
        int p = m.p;
        cost -= log2(b ? (double)p / 4096.0 : 1.0 - (double)p / 4096.0);
        m_update(&m, b, 1024);
    }
    printf("p=0.1 random cost per bit %.4f (expect 0.469)\n", cost / 100000);
    return 0;
}
