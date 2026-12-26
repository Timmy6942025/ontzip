#include "probe.h"
#ifndef PROBE_EXTRA
#error PROBE_EXTRA missing
#endif
int32_t probe_add(int32_t a, int32_t b) { return a + b + PROBE_EXTRA - 7; }
