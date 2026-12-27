#ifndef HDR_H
#define HDR_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct {
    uint8_t *raw; size_t raw_len;
    int n;
    uint64_t *hdr_start, *hdr_end, *seq_start, *len, *qual_start;
} Fastq;

typedef struct {
    uint64_t uuid_start, runid_start, runid_len, sample_start, sample_len;
    uint64_t read_val, ch_val;
    int64_t time_val;
} HdrFields;

static inline int hex_val(uint8_t c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 16;
}
static inline uint8_t hex_char(int v) { return v < 10 ? '0' + v : 'a' + (v - 10); }

static inline int starts_with_at(const uint8_t *raw, uint64_t pos, const char *lit) {
    for (int i = 0; lit[i]; i++) if (raw[pos + i] != (uint8_t)lit[i]) return 0;
    return 1;
}
static inline int bytes_eq(const uint8_t *raw, uint64_t a1, uint64_t b1, uint64_t a2, uint64_t b2) {
    if (b1 - a1 != b2 - a2) return 0;
    for (uint64_t i = 0; i < b1 - a1; i++) if (raw[a1 + i] != raw[a2 + i]) return 0;
    return 1;
}
static inline int parse_u64_range(const uint8_t *raw, uint64_t start, uint64_t end, uint64_t *out) {
    if (end <= start) return 0;
    uint64_t v = 0;
    for (uint64_t i = start; i < end; i++) {
        uint8_t c = raw[i];
        if (c < '0' || c > '9') return 0;
        v = v * 10 + (c - '0');
    }
    *out = v; return 1;
}
static inline int parse_digits_checked(const uint8_t *raw, uint64_t start, uint64_t count, uint64_t *out) {
    uint64_t v = 0;
    for (uint64_t i = 0; i < count; i++) {
        uint8_t c = raw[start + i];
        if (c < '0' || c > '9') return 0;
        v = v * 10 + (c - '0');
    }
    *out = v; return 1;
}
static inline int64_t days_from_civil(int64_t y0, int64_t m, int64_t d) {
    int64_t y = (m <= 2) ? y0 - 1 : y0;
    int64_t era = (y >= 0) ? y / 400 : (y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t mp = (m > 2) ? m - 3 : m + 9;
    int64_t doy = (153 * mp + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static inline void civil_from_days(int64_t z0, int64_t *yy, int64_t *mm, int64_t *dd) {
    int64_t z = z0 + 719468;
    int64_t era = (z >= 0) ? z / 146097 : (z - 146096) / 146097;
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = yoe + era * 400;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    int64_t d = doy - (153 * mp + 2) / 5 + 1;
    int64_t m = (mp < 10) ? mp + 3 : mp - 9;
    int64_t y2 = (m <= 2) ? y + 1 : y;
    *yy = y2; *mm = m; *dd = d;
}
static inline int parse_hdr(const uint8_t *raw, uint64_t start, uint64_t end, HdrFields *f) {
    if (end <= start + 1 || raw[start] != '@') return 0;
    uint64_t sp1 = start; while (sp1 < end && raw[sp1] != ' ') sp1++;
    if (sp1 >= end) return 0;
    uint64_t uuid_start = start + 1;
    if (sp1 - uuid_start != 36) return 0;
    for (int i = 0; i < 36; i++) {
        uint8_t c = raw[uuid_start + i];
        int ok = (i == 8 || i == 13 || i == 18 || i == 23) ? (c == '-') : (hex_val(c) < 16);
        if (!ok) return 0;
    }
    uint64_t sp2 = sp1 + 1; while (sp2 < end && raw[sp2] != ' ') sp2++;
    if (sp2 >= end) return 0;
    if (sp2 - (sp1 + 1) != 46) return 0;
    if (!starts_with_at(raw, sp1 + 1, "runid=")) return 0;
    uint64_t runid_start = sp1 + 7;
    for (int i = 0; i < 40; i++) if (hex_val(raw[runid_start + i]) >= 16) return 0;
    uint64_t sp3 = sp2 + 1; while (sp3 < end && raw[sp3] != ' ') sp3++;
    if (sp3 >= end) return 0;
    if (!starts_with_at(raw, sp2 + 1, "sampleid=")) return 0;
    uint64_t sample_start = sp2 + 10;
    uint64_t sample_len = sp3 - sample_start;
    if (sample_len == 0) return 0;
    uint64_t sp4 = sp3 + 1; while (sp4 < end && raw[sp4] != ' ') sp4++;
    if (sp4 >= end) return 0;
    if (!starts_with_at(raw, sp3 + 1, "read=")) return 0;
    uint64_t read_val;
    if (!parse_u64_range(raw, sp3 + 6, sp4, &read_val)) return 0;
    uint64_t sp5 = sp4 + 1; while (sp5 < end && raw[sp5] != ' ') sp5++;
    if (sp5 >= end) return 0;
    if (!starts_with_at(raw, sp4 + 1, "ch=")) return 0;
    uint64_t ch_val;
    if (!parse_u64_range(raw, sp4 + 4, sp5, &ch_val)) return 0;
    if (!starts_with_at(raw, sp5 + 1, "start_time=")) return 0;
    uint64_t ts = sp5 + 12;
    if (end - ts != 20) return 0;
    if (raw[ts+4] != '-' || raw[ts+7] != '-' || raw[ts+10] != 'T' || raw[ts+13] != ':' || raw[ts+16] != ':' || raw[ts+19] != 'Z') return 0;
    uint64_t y, mo, d, h, mi, s;
    if (!parse_digits_checked(raw, ts, 4, &y)) return 0;
    if (!parse_digits_checked(raw, ts+5, 2, &mo)) return 0;
    if (!parse_digits_checked(raw, ts+8, 2, &d)) return 0;
    if (!parse_digits_checked(raw, ts+11, 2, &h)) return 0;
    if (!parse_digits_checked(raw, ts+14, 2, &mi)) return 0;
    if (!parse_digits_checked(raw, ts+17, 2, &s)) return 0;
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60) return 0;
    int64_t days = days_from_civil((int64_t)y, (int64_t)mo, (int64_t)d);
    int64_t t = days * 86400 + (int64_t)h * 3600 + (int64_t)mi * 60 + (int64_t)s;
    f->uuid_start = uuid_start; f->runid_start = runid_start; f->runid_len = 40;
    f->sample_start = sample_start; f->sample_len = sample_len;
    f->read_val = read_val; f->ch_val = ch_val; f->time_val = t;
    return 1;
}

typedef struct { uint8_t *p; size_t len, cap; } Buf;
static inline void buf_init(Buf *b, size_t cap) { b->p = (uint8_t*)malloc(cap); b->len = 0; b->cap = cap; }
static inline void buf_push(Buf *b, uint8_t v) {
    if (b->len == b->cap) { b->cap *= 2; b->p = (uint8_t*)realloc(b->p, b->cap); }
    b->p[b->len++] = v;
}
static inline void buf_bytes(Buf *b, const uint8_t *src, size_t n) {
    while (b->len + n > b->cap) { b->cap *= 2; b->p = (uint8_t*)realloc(b->p, b->cap); }
    memcpy(b->p + b->len, src, n); b->len += n;
}
static inline void push_varint(Buf *b, uint64_t v) {
    uint64_t x = v;
    while (x >= 128) { buf_push(b, (uint8_t)((x & 0x7F) | 0x80)); x >>= 7; }
    buf_push(b, (uint8_t)x);
}
static inline int read_varint(const uint8_t *src, size_t len, size_t *pos, uint64_t *out) {
    uint64_t v = 0; int shift = 0;
    for (;;) {
        if (*pos >= len) return 0;
        if (shift >= 64) return 0;
        uint8_t b = src[(*pos)++];
        v |= (uint64_t)(b & 0x7F) << shift;
        if (b < 128) break;
        shift += 7;
    }
    *out = v; return 1;
}
static inline uint64_t zigzag(int64_t v) { return ((uint64_t)v << 1) ^ (uint64_t)(v >> 63); }
static inline int64_t unzigzag(uint64_t v) { return (int64_t)(v >> 1) ^ (-(int64_t)(v & 1)); }
static inline void push_uuid_bytes(Buf *b, const uint8_t *raw, uint64_t start) {
    int hi = 0, k = 0;
    for (int i = 0; i < 36; i++) {
        uint8_t c = raw[start + i];
        if (c != '-') {
            int v = hex_val(c);
            if (k % 2 == 0) hi = v; else buf_push(b, (uint8_t)((hi << 4) | v));
            k++;
        }
    }
}
static inline void push_uuid_hex(Buf *b, const uint8_t *src, uint64_t start) {
    for (int i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) buf_push(b, '-');
        uint8_t v = src[start + i];
        buf_push(b, hex_char((v >> 4) & 0xF));
        buf_push(b, hex_char(v & 0xF));
    }
}
static inline void push_digits(Buf *b, uint64_t v, int width) {
    uint64_t div = 1;
    for (int i = 1; i < width; i++) div *= 10;
    uint64_t x = v;
    for (int i = 0; i < width; i++) {
        uint64_t d = x / div;
        buf_push(b, (uint8_t)('0' + d));
        x = x % div;
        if (div > 1) div /= 10;
    }
}
static inline void push_iso(Buf *b, int64_t t) {
    int64_t days = t / 86400;
    int64_t secs = t % 86400;
    if (secs < 0) { secs += 86400; days--; }
    int64_t y, m, d;
    civil_from_days(days, &y, &m, &d);
    int64_t h = secs / 3600, mi = (secs % 3600) / 60, s = secs % 60;
    push_digits(b, (uint64_t)y, 4); buf_push(b, '-');
    push_digits(b, (uint64_t)m, 2); buf_push(b, '-');
    push_digits(b, (uint64_t)d, 2); buf_push(b, 'T');
    push_digits(b, (uint64_t)h, 2); buf_push(b, ':');
    push_digits(b, (uint64_t)mi, 2); buf_push(b, ':');
    push_digits(b, (uint64_t)s, 2); buf_push(b, 'Z');
}

static inline int parse_fastq(uint8_t *raw, size_t raw_len, Fastq *fq) {
    if (raw_len == 0 || raw[raw_len-1] != '\n') return 0;
    int cap = 4096;
    fq->raw = raw; fq->raw_len = raw_len; fq->n = 0;
    fq->hdr_start = (uint64_t*)malloc(cap*8); fq->hdr_end = (uint64_t*)malloc(cap*8);
    fq->seq_start = (uint64_t*)malloc(cap*8); fq->len = (uint64_t*)malloc(cap*8);
    fq->qual_start = (uint64_t*)malloc(cap*8);
    size_t pos = 0;
    while (pos < raw_len) {
        size_t h_end = pos; while (h_end < raw_len && raw[h_end] != '\n') h_end++;
        if (h_end >= raw_len) return 0;
        size_t s_start = h_end + 1;
        size_t s_end = s_start; while (s_end < raw_len && raw[s_end] != '\n') s_end++;
        if (s_end >= raw_len) return 0;
        size_t p_start = s_end + 1;
        size_t p_end = p_start; while (p_end < raw_len && raw[p_end] != '\n') p_end++;
        if (p_end >= raw_len) return 0;
        size_t q_start = p_end + 1;
        size_t q_end = q_start; while (q_end < raw_len && raw[q_end] != '\n') q_end++;
        if (q_end >= raw_len) return 0;
        uint64_t len = s_end - s_start;
        if (q_end - q_start != len) return 0;
        for (uint64_t i = 0; i < len; i++) {
            uint8_t c = raw[s_start + i];
            if (!(c=='A'||c=='C'||c=='G'||c=='T')) return 0;
            uint8_t q = raw[q_start + i];
            if (q < 34 || q > 123 || q == 122) return 0;
        }
        if (fq->n == cap) {
            cap *= 2;
            fq->hdr_start = (uint64_t*)realloc(fq->hdr_start, cap*8); fq->hdr_end = (uint64_t*)realloc(fq->hdr_end, cap*8);
            fq->seq_start = (uint64_t*)realloc(fq->seq_start, cap*8); fq->len = (uint64_t*)realloc(fq->len, cap*8);
            fq->qual_start = (uint64_t*)realloc(fq->qual_start, cap*8);
        }
        int i = fq->n++;
        fq->hdr_start[i] = pos; fq->hdr_end[i] = h_end; fq->seq_start[i] = s_start;
        fq->len[i] = len; fq->qual_start[i] = q_start;
        pos = q_end + 1;
    }
    return 1;
}

static inline uint8_t enc_headers(const Fastq *fq, Buf *hdr) {
    int n = fq->n;
    const uint8_t *raw = fq->raw;
    int plus_const = 1;
    for (int i = 0; i < n; i++) {
        uint64_t p = fq->seq_start[i] + fq->len[i] + 1;
        if (raw[p] != '+' || raw[p+1] != '\n') { plus_const = 0; break; }
    }
    HdrFields *fields = (HdrFields*)malloc(sizeof(HdrFields) * n);
    int tmpl_ok = 1;
    for (int i = 0; i < n; i++) {
        if (!parse_hdr(raw, fq->hdr_start[i], fq->hdr_end[i], &fields[i])) { tmpl_ok = 0; break; }
    }
    if (tmpl_ok) {
        for (int i = 1; i < n; i++) {
            if (!bytes_eq(raw, fields[0].runid_start, fields[0].runid_start + fields[0].runid_len, fields[i].runid_start, fields[i].runid_start + fields[i].runid_len)) { tmpl_ok = 0; break; }
            if (!bytes_eq(raw, fields[0].sample_start, fields[0].sample_start + fields[0].sample_len, fields[i].sample_start, fields[i].sample_start + fields[i].sample_len)) { tmpl_ok = 0; break; }
        }
    }
    uint8_t flags = (tmpl_ok ? 1 : 0) | (plus_const ? 2 : 0);
    if (tmpl_ok) {
        HdrFields f0 = fields[0];
        buf_push(hdr, (uint8_t)f0.runid_len);
        buf_bytes(hdr, raw + f0.runid_start, f0.runid_len);
        buf_push(hdr, (uint8_t)f0.sample_len);
        buf_bytes(hdr, raw + f0.sample_start, f0.sample_len);
        for (int i = 0; i < n; i++) push_uuid_bytes(hdr, raw, fields[i].uuid_start);
        for (int i = 0; i < n; i++) push_varint(hdr, fields[i].read_val);
        for (int i = 0; i < n; i++) push_varint(hdr, fields[i].ch_val);
        int64_t prev = 0;
        for (int i = 0; i < n; i++) {
            int64_t t = fields[i].time_val;
            push_varint(hdr, zigzag(t - prev));
            prev = t;
        }
    } else {
        for (int i = 0; i < n; i++) {
            push_varint(hdr, fq->hdr_end[i] - fq->hdr_start[i]);
            buf_bytes(hdr, raw + fq->hdr_start[i], fq->hdr_end[i] - fq->hdr_start[i]);
        }
    }
    for (int i = 0; i < n; i++) push_varint(hdr, fq->len[i]);
    if (!plus_const) {
        for (int i = 0; i < n; i++) {
            uint64_t p = fq->seq_start[i] + fq->len[i] + 1;
            uint64_t p_end = p; while (raw[p_end] != '\n') p_end++;
            push_varint(hdr, p_end - p);
            buf_bytes(hdr, raw + p, p_end - p);
        }
    }
    free(fields);
    return flags;
}

typedef struct {
    int n;
    uint64_t *lens;
    uint64_t *hdr_off, *hdr_len, *plus_off, *plus_len;
    Buf hdrs, pluses;
} DecodedHdr;

static inline int dec_headers(const uint8_t *src, size_t slen, size_t *pos, int n, uint8_t flags, DecodedHdr *out) {
    out->n = n;
    out->lens = (uint64_t*)malloc(n*8);
    out->hdr_off = (uint64_t*)malloc(n*8); out->hdr_len = (uint64_t*)malloc(n*8);
    out->plus_off = (uint64_t*)malloc(n*8); out->plus_len = (uint64_t*)malloc(n*8);
    buf_init(&out->hdrs, (size_t)n * 128 + 1024);
    buf_init(&out->pluses, 16);
    if (flags & 1) {
        if (*pos >= slen) return 0;
        uint64_t rl = src[(*pos)++];
        if (rl > slen - *pos) return 0;
        uint64_t runid_start = *pos; *pos += rl;
        if (*pos >= slen) return 0;
        uint64_t sl = src[(*pos)++];
        if (sl > slen - *pos) return 0;
        uint64_t sample_start = *pos; *pos += sl;
        if ((uint64_t)n > (slen - *pos) / 16) return 0;
        uint64_t uuid_start = *pos; *pos += (uint64_t)n * 16;
        uint64_t *reads = (uint64_t*)malloc(n*8), *chs = (uint64_t*)malloc(n*8);
        int64_t *times = (int64_t*)malloc(n*8);
        for (int i = 0; i < n; i++) if (!read_varint(src, slen, pos, &reads[i])) return 0;
        for (int i = 0; i < n; i++) if (!read_varint(src, slen, pos, &chs[i])) return 0;
        int64_t prev = 0;
        for (int i = 0; i < n; i++) {
            uint64_t v;
            if (!read_varint(src, slen, pos, &v)) return 0;
            int64_t t = prev + unzigzag(v);
            if (t < -62135596800LL || t > 253402300799LL) return 0;
            times[i] = t; prev = t;
        }
        for (int i = 0; i < n; i++) {
            out->hdr_off[i] = out->hdrs.len;
            buf_push(&out->hdrs, '@');
            push_uuid_hex(&out->hdrs, src, uuid_start + (uint64_t)i * 16);
            buf_bytes(&out->hdrs, (const uint8_t*)" runid=", 7);
            buf_bytes(&out->hdrs, src + runid_start, rl);
            buf_bytes(&out->hdrs, (const uint8_t*)" sampleid=", 10);
            buf_bytes(&out->hdrs, src + sample_start, sl);
            buf_bytes(&out->hdrs, (const uint8_t*)" read=", 6);
            char tmp[32]; int tl = snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)reads[i]);
            buf_bytes(&out->hdrs, (const uint8_t*)tmp, tl);
            buf_bytes(&out->hdrs, (const uint8_t*)" ch=", 4);
            tl = snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)chs[i]);
            buf_bytes(&out->hdrs, (const uint8_t*)tmp, tl);
            buf_bytes(&out->hdrs, (const uint8_t*)" start_time=", 12);
            push_iso(&out->hdrs, times[i]);
            out->hdr_len[i] = out->hdrs.len - out->hdr_off[i];
        }
        free(reads); free(chs); free(times);
    } else {
        for (int i = 0; i < n; i++) {
            uint64_t hl;
            if (!read_varint(src, slen, pos, &hl)) return 0;
            if (hl > slen - *pos) return 0;
            out->hdr_off[i] = out->hdrs.len;
            buf_bytes(&out->hdrs, src + *pos, hl);
            *pos += hl;
            out->hdr_len[i] = hl;
        }
    }
    for (int i = 0; i < n; i++) if (!read_varint(src, slen, pos, &out->lens[i])) return 0;
    if ((flags & 2) == 0) {
        for (int i = 0; i < n; i++) {
            uint64_t pl;
            if (!read_varint(src, slen, pos, &pl)) return 0;
            if (pl > slen - *pos) return 0;
            out->plus_off[i] = out->pluses.len;
            buf_bytes(&out->pluses, src + *pos, pl);
            *pos += pl;
            out->plus_len[i] = pl;
        }
    } else {
        for (int i = 0; i < n; i++) { out->plus_off[i] = 0; out->plus_len[i] = 1; }
    }
    return 1;
}
#endif
