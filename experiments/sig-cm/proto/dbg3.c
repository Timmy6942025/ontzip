#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
// 20-bit p + 10-bit count packed in u32
static uint16_t recip_tab[1026];
static void init_recip(int limit) { for (int i = 0; i <= limit; i++) recip_tab[i] = (uint16_t)(65536 / (i + 2)); }
static inline uint32_t m_update(uint32_t m, int b, int limit) {
    int p = (int)(m & 0xFFFFF);
    int c = (int)(m >> 20);
    int target = b ? 1048576 : 0;
    int64_t d = ((int64_t)(target - p) * (int64_t)recip_tab[c] + 32768) >> 16;
    int np = p + (int)d;
    if (np < 1) np = 1; if (np > 1048575) np = 1048575;
    int nc = c < limit ? c + 1 : c;
    return (uint32_t)np | ((uint32_t)nc << 20);
}
int main() {
    init_recip(1023);
    int n = 2000000;
    uint64_t seed = 123;
    double cost_pc = 0, cost_cnt = 0;
    uint32_t *mpc = malloc(sizeof(uint32_t) * 1000 * 64);
    uint16_t *cnt = calloc(1000 * 64 * 2, sizeof(uint16_t));
    for (int i = 0; i < 1000 * 64; i++) mpc[i] = 524288;
    for (int i = 0; i < n; i++) {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        int c = (seed >> 20) % 1000;
        int node = 1 + ((seed >> 40) % 63);
        int p1 = (c % 64) * 64 + 32;
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        int b = ((seed >> 33) % 4096) < (uint64_t)p1;
        uint32_t *mm = &mpc[c * 64 + node];
        int p12 = (int)((*mm & 0xFFFFF) >> 8); if (p12 < 1) p12 = 1; if (p12 > 4095) p12 = 4095;
        cost_pc -= log2(b ? (double)p12 / 4096.0 : 1.0 - (double)p12 / 4096.0);
        *mm = m_update(*mm, b, 1023);
        uint16_t *cc = &cnt[(c * 64 + node) * 2];
        double pp = ((double)cc[1] + 0.5) / ((double)cc[0] + (double)cc[1] + 1.0);
        cost_cnt -= log2(b ? pp : 1.0 - pp);
        cc[b]++;
        if ((int)cc[0] + (int)cc[1] >= 1024) { cc[0] = (cc[0] + 1) >> 1; cc[1] = (cc[1] + 1) >> 1; }
    }
    printf("pc20 %.5f cnt %.5f per bit\n", cost_pc / n, cost_cnt / n);
    return 0;
}
