#ifndef RC_H
#define RC_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define RC_TOP 0x01000000u

typedef struct {
    uint64_t low;
    uint32_t range;
    uint8_t cache;
    uint64_t cache_size;
    uint8_t *out;
    size_t len, cap;
} RangeEnc;

static inline void rc_enc_init(RangeEnc *e, size_t cap) {
    e->low = 0; e->range = 0xFFFFFFFFu; e->cache = 0; e->cache_size = 1;
    e->out = (uint8_t*)malloc(cap); e->len = 0; e->cap = cap;
}
static inline void rc_put(RangeEnc *e, uint8_t b) {
    if (e->len == e->cap) { e->cap *= 2; e->out = (uint8_t*)realloc(e->out, e->cap); }
    e->out[e->len++] = b;
}
static inline void rc_shift_low(RangeEnc *e) {
    if (e->low < 0xFF000000ULL || e->low > 0xFFFFFFFFULL) {
        uint8_t temp = e->cache;
        do {
            rc_put(e, (uint8_t)(temp + (e->low >> 32)));
            temp = 0xFF;
            e->cache_size--;
        } while (e->cache_size != 0);
        e->cache = (uint8_t)((e->low >> 24) & 0xFF);
    }
    e->cache_size++;
    e->low = (e->low << 8) & 0xFFFFFFFFULL;
}
static inline void rc_encode_bit(RangeEnc *e, uint32_t bit, uint32_t p1) {
    uint32_t bound = (e->range >> 12) * p1;
    if (bit != 0) { e->range = bound; }
    else { e->low += bound; e->range -= bound; }
    while (e->range < RC_TOP) { e->range <<= 8; rc_shift_low(e); }
}
static inline void rc_encode_freq(RangeEnc *e, uint32_t cum, uint32_t freq, uint32_t total) {
    uint32_t r = e->range / total;
    e->low += (uint64_t)r * cum;
    e->range = r * freq;
    while (e->range < RC_TOP) { e->range <<= 8; rc_shift_low(e); }
}
static inline void rc_enc_finish(RangeEnc *e) {
    for (int i = 0; i < 5; i++) rc_shift_low(e);
}

typedef struct {
    uint32_t code, range;
    const uint8_t *src;
    size_t len, pos;
    uint64_t over;
} RangeDec;

static inline uint32_t rc_next_byte(RangeDec *d) {
    uint32_t b = 0;
    if (d->pos < d->len) { b = d->src[d->pos++]; } else { d->over++; }
    return b;
}
static inline void rc_dec_init(RangeDec *d, const uint8_t *src, size_t len) {
    d->code = 0; d->range = 0xFFFFFFFFu; d->src = src; d->len = len; d->pos = 0; d->over = 0;
    for (int i = 0; i < 5; i++) d->code = (d->code << 8) | rc_next_byte(d);
}
static inline uint32_t rc_decode_bit(RangeDec *d, uint32_t p1) {
    uint32_t bound = (d->range >> 12) * p1;
    uint32_t bit = 0;
    if (d->code < bound) { d->range = bound; bit = 1; }
    else { d->code -= bound; d->range -= bound; }
    while (d->range < RC_TOP) { d->range <<= 8; d->code = (d->code << 8) | rc_next_byte(d); }
    return bit;
}
static inline uint32_t rc_decode_freq(RangeDec *d, uint32_t total, const uint32_t *cum, const uint32_t *freq, int n) {
    uint32_t r = d->range / total;
    uint32_t v = d->code / r;
    // binary search for s with cum[s] <= v < cum[s]+freq[s]
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        int mid = (lo + hi + 1) >> 1;
        if (cum[mid] <= v) lo = mid; else hi = mid - 1;
    }
    int s = lo;
    d->code -= r * cum[s];
    d->range = r * freq[s];
    while (d->range < RC_TOP) { d->range <<= 8; d->code = (d->code << 8) | rc_next_byte(d); }
    return (uint32_t)s;
}
#endif
