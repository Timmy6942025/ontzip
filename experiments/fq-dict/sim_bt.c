#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
int main(int argc, char **argv) {
    int shift = (argc > 1) ? atoi(argv[1]) : 5;
    int bits = (argc > 2) ? atoi(argv[2]) : 11;
    int total = 1 << bits;
    int half = total >> 1;
    uint16_t *probs = malloc(65536 * sizeof(uint16_t));
    for (int i = 0; i < 65536; i++) probs[i] = half;
    int prev = 0;
    double bitsum = 0.0;
    long long n = 0;
    int c;
    while ((c = getchar()) != EOF) {
        int node = 1;
        for (int bp = 7; bp >= 0; bp--) {
            int bit = (c >> bp) & 1;
            int idx = (prev << 8) | node;
            int p = probs[idx];
            double pbit = (double)p / (double)total;
            if (bit == 0) { bitsum += -log2(pbit); p += (total - p) >> shift; }
            else { bitsum += -log2(1.0 - pbit); p -= p >> shift; }
            probs[idx] = (uint16_t)p;
            node = (node << 1) | bit;
        }
        prev = c;
        n++;
    }
    printf("shift %d bits %d bytes %lld bits_per_byte %.6f total_bytes %.0f\n", shift, bits, n, bitsum / (double)n, bitsum / 8.0);
    return 0;
}
