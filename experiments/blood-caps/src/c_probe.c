#include <stdint.h>
#include <stddef.h>

int64_t probe_sum_ptr(const int64_t *p, size_t n) {
    int64_t s = 0;
    for (size_t i = 0; i < n; i++) s += p[i];
    return s;
}

void probe_scale_ptr(int64_t *p, size_t n, int64_t k) {
    for (size_t i = 0; i < n; i++) p[i] *= k;
}
