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
    // synthetic: context 0..999, bit prob depends on context: p1 = (c % 64)/64
    int n = 2000000;
    uint64_t seed = 123;
    double cost_pc = 0, cost_cnt = 0;
    M *mpc = malloc(sizeof(M) * 1000 * 64);
    uint16_t *cnt = calloc(1000 * 64 * 2, sizeof(uint16_t));
    for (int i = 0; i < 1000 * 64; i++) { mpc[i].p = 2048; mpc[i].c = 0; }
    for (int i = 0; i < n; i++) {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        int c = (seed >> 20) % 1000;
        int node = 1 + ((seed >> 40) % 63);
        int p1 = (c % 64) * 64 + 32; // 32..4095
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        int b = ((seed >> 33) % 4096) < (uint64_t)p1;
        // pc
        M *mm = &mpc[c * 64 + node];
        int p = mm->p; if (p < 1) p = 1; if (p > 4095) p = 4095;
        cost_pc -= log2(b ? (double)p / 4096.0 : 1.0 - (double)p / 4096.0);
        m_update(mm, b, 1024);
        // cnt
        uint16_t *cc = &cnt[(c * 64 + node) * 2];
        double pp = ((double)cc[1] + 0.5) / ((double)cc[0] + (double)cc[1] + 1.0);
        cost_cnt -= log2(b ? pp : 1.0 - pp);
        cc[b]++;
        if ((int)cc[0] + (int)cc[1] >= 1024) { cc[0] = (cc[0] + 1) >> 1; cc[1] = (cc[1] + 1) >> 1; }
    }
    printf("pc %.5f cnt %.5f per bit\n", cost_pc / n, cost_cnt / n);
    return 0;
}
