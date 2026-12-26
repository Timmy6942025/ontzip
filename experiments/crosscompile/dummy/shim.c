#include <stdint.h>
int32_t dummy_add(int32_t a, int32_t b);
int32_t shim_call(int32_t a, int32_t b) { return dummy_add(a, b); }
