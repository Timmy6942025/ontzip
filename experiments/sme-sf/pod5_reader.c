#include "pod5_reader.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "zstd160_api.h"
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

/* Vendored zstd 1.5.0 compression side (symbol-prefixed, see zstd150_lib.c). */
size_t vbz_zstd150_compress(const void *src, size_t src_size, void *dst,
                            size_t dst_cap, int level);
size_t vbz_zstd150_bound(size_t src_size);
unsigned vbz_zstd150_is_error(size_t code);
const char *vbz_zstd150_version(void);

#define ARROW_NULL 1
#define ARROW_INT 2
#define ARROW_FLOAT 3
#define ARROW_BINARY 4
#define ARROW_UTF8 5
#define ARROW_BOOL 6
#define ARROW_DECIMAL 7
#define ARROW_DATE 8
#define ARROW_TIME 9
#define ARROW_TIMESTAMP 10
#define ARROW_INTERVAL 11
#define ARROW_LIST 12
#define ARROW_STRUCT 13
#define ARROW_UNION 14
#define ARROW_FIXED_SIZE_BINARY 15
#define ARROW_FIXED_SIZE_LIST 16
#define ARROW_MAP 17
#define ARROW_DURATION 18
#define ARROW_LARGE_BINARY 19
#define ARROW_LARGE_UTF8 20
#define ARROW_LARGE_LIST 21
#define ARROW_RUN_END_ENCODED 22
#define ARROW_BINARY_VIEW 23
#define ARROW_UTF8_VIEW 24
#define ARROW_LIST_VIEW 25
#define ARROW_LARGE_LIST_VIEW 26

#define MSG_SCHEMA 1
#define MSG_DICTIONARY_BATCH 2
#define MSG_RECORD_BATCH 3

#define POD5_CONTENT_READS 0
#define POD5_CONTENT_SIGNAL 1
#define POD5_CONTENT_RUN_INFO 4

static const uint8_t POD5_MAGIC[8] = {0x8b, 'P', 'O', 'D', 0x0d, 0x0a, 0x1a, 0x0a};
static const uint8_t FOOTER_MAGIC[8] = {'F', 'O', 'O', 'T', 'E', 'R', 0, 0};

static void set_err(char *err, size_t cap, const char *fmt, ...) {
    if (!err || cap == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, cap, fmt, ap);
    va_end(ap);
}

static uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int16_t rd_i16(const uint8_t *p) { return (int16_t)rd_u16(p); }

static uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static int32_t rd_i32(const uint8_t *p) { return (int32_t)rd_u32(p); }

static uint64_t rd_u64(const uint8_t *p) {
    return (uint64_t)rd_u32(p) | ((uint64_t)rd_u32(p + 4) << 32);
}

static int64_t rd_i64(const uint8_t *p) { return (int64_t)rd_u64(p); }

static int fb_ok(size_t len, size_t off, size_t n) {
    return off <= len && n <= len - off;
}

static size_t fb_field_pos(const uint8_t *buf, size_t len, size_t table, int idx) {
    if (!fb_ok(len, table, 4)) return 0;
    int32_t soff = rd_i32(buf + table);
    int64_t vt = (int64_t)table - (int64_t)soff;
    if (vt < 0 || !fb_ok(len, (size_t)vt, 4)) return 0;
    uint16_t vlen = rd_u16(buf + (size_t)vt);
    if (vlen < 4 || !fb_ok(len, (size_t)vt, vlen)) return 0;
    size_t slot = 4 + (size_t)idx * 2;
    if (slot + 2 > vlen) return 0;
    uint16_t off = rd_u16(buf + (size_t)vt + slot);
    if (off == 0) return 0;
    size_t pos = table + off;
    if (pos >= len) return 0;
    return pos;
}

static int fb_root(const uint8_t *buf, size_t len, size_t *out) {
    if (len < 4) return 0;
    size_t t = rd_u32(buf);
    if (t >= len) return 0;
    *out = t;
    return 1;
}

static int fb_u8(const uint8_t *buf, size_t len, size_t table, int idx, uint8_t *out,
                 uint8_t def) {
    size_t p = fb_field_pos(buf, len, table, idx);
    if (!p) {
        *out = def;
        return 1;
    }
    if (p >= len) return 0;
    *out = buf[p];
    return 1;
}

static int fb_i16(const uint8_t *buf, size_t len, size_t table, int idx, int16_t *out,
                  int16_t def) {
    size_t p = fb_field_pos(buf, len, table, idx);
    if (!p) {
        *out = def;
        return 1;
    }
    if (!fb_ok(len, p, 2)) return 0;
    *out = rd_i16(buf + p);
    return 1;
}

static int fb_i32(const uint8_t *buf, size_t len, size_t table, int idx, int32_t *out,
                  int32_t def) {
    size_t p = fb_field_pos(buf, len, table, idx);
    if (!p) {
        *out = def;
        return 1;
    }
    if (!fb_ok(len, p, 4)) return 0;
    *out = rd_i32(buf + p);
    return 1;
}

static int fb_i64(const uint8_t *buf, size_t len, size_t table, int idx, int64_t *out,
                  int64_t def) {
    size_t p = fb_field_pos(buf, len, table, idx);
    if (!p) {
        *out = def;
        return 1;
    }
    if (!fb_ok(len, p, 8)) return 0;
    *out = rd_i64(buf + p);
    return 1;
}

static int fb_table_field(const uint8_t *buf, size_t len, size_t table, int idx,
                          size_t *out, int *present) {
    size_t p = fb_field_pos(buf, len, table, idx);
    if (!p) {
        *out = 0;
        *present = 0;
        return 1;
    }
    if (!fb_ok(len, p, 4)) return 0;
    size_t t = p + rd_u32(buf + p);
    if (t >= len) return 0;
    *out = t;
    *present = 1;
    return 1;
}

static int fb_vector_field(const uint8_t *buf, size_t len, size_t table, int idx,
                           size_t elem_size, size_t *out_data, uint32_t *out_n,
                           int *present) {
    size_t p = fb_field_pos(buf, len, table, idx);
    if (!p) {
        *out_data = 0;
        *out_n = 0;
        *present = 0;
        return 1;
    }
    if (!fb_ok(len, p, 4)) return 0;
    size_t vp = p + rd_u32(buf + p);
    if (!fb_ok(len, vp, 4)) return 0;
    uint32_t n = rd_u32(buf + vp);
    size_t data = vp + 4;
    if (elem_size > 0) {
        if ((uint64_t)n * (uint64_t)elem_size > (uint64_t)(len - data)) return 0;
    } else if ((uint64_t)n > (uint64_t)(len - data)) {
        return 0;
    }
    *out_data = data;
    *out_n = n;
    *present = 1;
    return 1;
}

static int fb_string_field(const uint8_t *buf, size_t len, size_t table, int idx,
                           const uint8_t **out, size_t *out_len) {
    size_t p = fb_field_pos(buf, len, table, idx);
    if (!p) {
        *out = NULL;
        *out_len = 0;
        return 1;
    }
    if (!fb_ok(len, p, 4)) return 0;
    size_t sp = p + rd_u32(buf + p);
    if (!fb_ok(len, sp, 4)) return 0;
    uint32_t n = rd_u32(buf + sp);
    if (!fb_ok(len, sp + 4, n)) return 0;
    *out = buf + sp + 4;
    *out_len = n;
    return 1;
}

typedef struct arrow_field {
    char name[64];
    uint8_t type_kind;
    uint8_t type_bits;
    uint8_t type_signed;
    uint8_t float_precision;
    int32_t fixed_size;
    int64_t dict_id;
    uint8_t dict_index_bits;
    uint8_t dict_index_signed;
    int32_t n_children;
    struct arrow_field *children;
    int32_t node_index;
    int32_t buffer_index;
    int32_t n_nodes;
    int32_t n_buffers;
} arrow_field;

typedef struct arrow_batch {
    const uint8_t *nodes;
    int32_t n_nodes;
    const uint8_t *buffers;
    int32_t n_buffers;
    const uint8_t *body;
    int64_t body_len;
    int64_t nrows;
    int64_t row_offset;
} arrow_batch;

typedef struct dict_entry {
    int64_t id;
    uint8_t type_kind;
    const uint8_t *offsets;
    int64_t offsets_len;
    int offsets_is_64;
    const uint8_t *data;
    int64_t data_len;
    int64_t n_values;
} dict_entry;

typedef struct arrow_file {
    const uint8_t *data;
    size_t size;
    arrow_field *fields;
    int32_t n_fields;
    int32_t total_nodes;
    int32_t total_buffers;
    arrow_batch *batches;
    int32_t n_batches;
    dict_entry *dicts;
    int32_t n_dicts;
} arrow_file;

static int field_own_buffers(const arrow_field *f) {
    if (f->dict_id >= 0) return 2;
    switch (f->type_kind) {
        case ARROW_NULL:
            return 0;
        case ARROW_INT:
        case ARROW_FLOAT:
        case ARROW_BOOL:
        case ARROW_DECIMAL:
        case ARROW_DATE:
        case ARROW_TIME:
        case ARROW_TIMESTAMP:
        case ARROW_DURATION:
        case ARROW_FIXED_SIZE_BINARY:
            return 2;
        case ARROW_BINARY:
        case ARROW_UTF8:
        case ARROW_LARGE_BINARY:
        case ARROW_LARGE_UTF8:
            return 3;
        case ARROW_LIST:
        case ARROW_LARGE_LIST:
            return 2;
        case ARROW_STRUCT:
        case ARROW_FIXED_SIZE_LIST:
        case ARROW_MAP:
            return 1;
        default:
            return -1;
    }
}

static int layout_field(arrow_field *f, int32_t *node_idx, int32_t *buf_idx) {
    int own = field_own_buffers(f);
    if (own < 0) return 0;
    f->node_index = *node_idx;
    f->buffer_index = *buf_idx;
    *node_idx += 1;
    *buf_idx += own;
    for (int32_t i = 0; i < f->n_children; i++) {
        if (!layout_field(&f->children[i], node_idx, buf_idx)) return 0;
    }
    f->n_nodes = *node_idx - f->node_index;
    f->n_buffers = *buf_idx - f->buffer_index;
    return 1;
}

static void free_field(arrow_field *f) {
    for (int32_t i = 0; i < f->n_children; i++) free_field(&f->children[i]);
    free(f->children);
    f->children = NULL;
    f->n_children = 0;
}

static int parse_field(const uint8_t *buf, size_t len, size_t elem_pos,
                       arrow_field *out, char *err, size_t err_cap, int depth) {
    if (depth > 16) {
        set_err(err, err_cap, "arrow schema nesting too deep");
        return 0;
    }
    memset(out, 0, sizeof(*out));
    out->dict_id = -1;
    if (!fb_ok(len, elem_pos, 4)) {
        set_err(err, err_cap, "arrow field offset out of range");
        return 0;
    }
    size_t t = elem_pos + rd_u32(buf + elem_pos);
    if (t >= len) {
        set_err(err, err_cap, "arrow field table out of range");
        return 0;
    }
    const uint8_t *name = NULL;
    size_t name_len = 0;
    if (!fb_string_field(buf, len, t, 0, &name, &name_len)) {
        set_err(err, err_cap, "bad arrow field name");
        return 0;
    }
    size_t copy = name_len < sizeof(out->name) - 1 ? name_len : sizeof(out->name) - 1;
    if (copy > 0 && name) memcpy(out->name, name, copy);
    out->name[copy] = '\0';

    uint8_t tt = 0;
    if (!fb_u8(buf, len, t, 2, &tt, 0)) {
        set_err(err, err_cap, "bad arrow field type");
        return 0;
    }
    out->type_kind = tt;

    size_t tp = 0;
    int present = 0;
    if (!fb_table_field(buf, len, t, 3, &tp, &present)) {
        set_err(err, err_cap, "bad arrow type table");
        return 0;
    }
    if (present) {
        if (tt == ARROW_INT) {
            int32_t bw = 0;
            uint8_t sg = 0;
            if (!fb_i32(buf, len, tp, 0, &bw, 0) || !fb_u8(buf, len, tp, 1, &sg, 0)) {
                set_err(err, err_cap, "bad arrow int type");
                return 0;
            }
            out->type_bits = (uint8_t)bw;
            out->type_signed = sg;
        } else if (tt == ARROW_FLOAT) {
            int16_t pr = 0;
            if (!fb_i16(buf, len, tp, 0, &pr, 0)) {
                set_err(err, err_cap, "bad arrow float type");
                return 0;
            }
            out->float_precision = (uint8_t)pr;
        } else if (tt == ARROW_FIXED_SIZE_BINARY) {
            int32_t bw = 0;
            if (!fb_i32(buf, len, tp, 0, &bw, 0)) {
                set_err(err, err_cap, "bad arrow fixed_size_binary type");
                return 0;
            }
            out->fixed_size = bw;
        }
    }

    size_t dp = 0;
    int dpresent = 0;
    if (!fb_table_field(buf, len, t, 4, &dp, &dpresent)) {
        set_err(err, err_cap, "bad arrow dictionary encoding");
        return 0;
    }
    if (dpresent) {
        int64_t id = 0;
        if (!fb_i64(buf, len, dp, 0, &id, 0)) {
            set_err(err, err_cap, "bad arrow dictionary id");
            return 0;
        }
        out->dict_id = id;
        size_t itp = 0;
        int ipresent = 0;
        if (!fb_table_field(buf, len, dp, 1, &itp, &ipresent)) {
            set_err(err, err_cap, "bad arrow dictionary index type");
            return 0;
        }
        if (ipresent) {
            int32_t bw = 0;
            uint8_t sg = 0;
            if (!fb_i32(buf, len, itp, 0, &bw, 0) || !fb_u8(buf, len, itp, 1, &sg, 0)) {
                set_err(err, err_cap, "bad arrow dictionary index int type");
                return 0;
            }
            out->dict_index_bits = (uint8_t)bw;
            out->dict_index_signed = sg;
        } else {
            out->dict_index_bits = 32;
            out->dict_index_signed = 1;
        }
    }

    size_t cdata = 0;
    uint32_t cn = 0;
    int cpresent = 0;
    if (!fb_vector_field(buf, len, t, 5, 4, &cdata, &cn, &cpresent)) {
        set_err(err, err_cap, "bad arrow children vector");
        return 0;
    }
    if (cpresent && cn > 0) {
        out->children = (arrow_field *)calloc(cn, sizeof(arrow_field));
        if (!out->children) {
            set_err(err, err_cap, "out of memory");
            return 0;
        }
        out->n_children = (int32_t)cn;
        for (uint32_t i = 0; i < cn; i++) {
            if (!parse_field(buf, len, cdata + (size_t)i * 4, &out->children[i], err,
                             err_cap, depth + 1)) {
                return 0;
            }
        }
    }
    return 1;
}

static int parse_schema(const uint8_t *fb, size_t fb_len, size_t schema_table,
                        arrow_file *out, char *err, size_t err_cap) {
    int16_t endian = 0;
    if (!fb_i16(fb, fb_len, schema_table, 0, &endian, 0)) {
        set_err(err, err_cap, "bad arrow schema endianness");
        return 0;
    }
    if (endian != 0) {
        set_err(err, err_cap, "big-endian arrow unsupported");
        return 0;
    }
    size_t fdata = 0;
    uint32_t fn = 0;
    int fpresent = 0;
    if (!fb_vector_field(fb, fb_len, schema_table, 1, 4, &fdata, &fn, &fpresent) ||
        !fpresent) {
        set_err(err, err_cap, "bad arrow schema fields");
        return 0;
    }
    out->fields = (arrow_field *)calloc(fn ? fn : 1, sizeof(arrow_field));
    if (!out->fields) {
        set_err(err, err_cap, "out of memory");
        return 0;
    }
    out->n_fields = (int32_t)fn;
    for (uint32_t i = 0; i < fn; i++) {
        if (!parse_field(fb, fb_len, fdata + (size_t)i * 4, &out->fields[i], err,
                         err_cap, 0)) {
            return 0;
        }
    }
    int32_t node_idx = 0;
    int32_t buf_idx = 0;
    for (uint32_t i = 0; i < fn; i++) {
        if (!layout_field(&out->fields[i], &node_idx, &buf_idx)) {
            set_err(err, err_cap, "unsupported arrow type in schema field '%s'",
                    out->fields[i].name);
            return 0;
        }
    }
    out->total_nodes = node_idx;
    out->total_buffers = buf_idx;
    return 1;
}

static int parse_message(const uint8_t *data, size_t size, int64_t block_off,
                         const uint8_t **out_meta, size_t *out_meta_len,
                         const uint8_t **out_body, int64_t *out_body_len,
                         uint8_t *out_header_type, size_t *out_header_table,
                         char *err, size_t err_cap) {
    if (block_off < 0 || (uint64_t)block_off > (uint64_t)size ||
        (uint64_t)size - (uint64_t)block_off < 8) {
        set_err(err, err_cap, "arrow message offset out of range");
        return 0;
    }
    size_t off = (size_t)block_off;
    uint32_t first = rd_u32(data + off);
    size_t meta_off;
    uint32_t meta_len;
    if (first == 0xFFFFFFFFu) {
        meta_len = rd_u32(data + off + 4);
        meta_off = off + 8;
    } else {
        meta_len = first;
        meta_off = off + 4;
    }
    if (meta_len == 0 || !fb_ok(size, meta_off, meta_len)) {
        set_err(err, err_cap, "arrow message metadata out of range");
        return 0;
    }
    const uint8_t *meta = data + meta_off;
    size_t root = 0;
    if (!fb_root(meta, meta_len, &root)) {
        set_err(err, err_cap, "bad arrow message flatbuffer");
        return 0;
    }
    uint8_t htype = 0;
    if (!fb_u8(meta, meta_len, root, 1, &htype, 0)) {
        set_err(err, err_cap, "bad arrow message header type");
        return 0;
    }
    size_t htable = 0;
    int hpresent = 0;
    if (!fb_table_field(meta, meta_len, root, 2, &htable, &hpresent) || !hpresent) {
        set_err(err, err_cap, "missing arrow message header");
        return 0;
    }
    int64_t body_len = 0;
    if (!fb_i64(meta, meta_len, root, 3, &body_len, 0)) {
        set_err(err, err_cap, "bad arrow message body length");
        return 0;
    }
    if (body_len < 0) {
        set_err(err, err_cap, "negative arrow message body length");
        return 0;
    }
    size_t body_off = meta_off + meta_len;
    if (!fb_ok(size, body_off, (size_t)body_len)) {
        set_err(err, err_cap, "arrow message body out of range");
        return 0;
    }
    *out_meta = meta;
    *out_meta_len = meta_len;
    *out_body = data + body_off;
    *out_body_len = body_len;
    *out_header_type = htype;
    *out_header_table = htable;
    return 1;
}

static int parse_record_batch(const uint8_t *meta, size_t meta_len, size_t rb_table,
                              const uint8_t *body, int64_t body_len, arrow_batch *out,
                              char *err, size_t err_cap) {
    memset(out, 0, sizeof(*out));
    int64_t nrows = 0;
    if (!fb_i64(meta, meta_len, rb_table, 0, &nrows, 0) || nrows < 0) {
        set_err(err, err_cap, "bad arrow record batch length");
        return 0;
    }
    size_t ndata = 0;
    uint32_t nn = 0;
    int npresent = 0;
    if (!fb_vector_field(meta, meta_len, rb_table, 1, 16, &ndata, &nn, &npresent)) {
        set_err(err, err_cap, "bad arrow record batch nodes");
        return 0;
    }
    size_t bdata = 0;
    uint32_t bn = 0;
    int bpresent = 0;
    if (!fb_vector_field(meta, meta_len, rb_table, 2, 16, &bdata, &bn, &bpresent)) {
        set_err(err, err_cap, "bad arrow record batch buffers");
        return 0;
    }
    size_t ctable = 0;
    int cpresent = 0;
    if (!fb_table_field(meta, meta_len, rb_table, 3, &ctable, &cpresent)) {
        set_err(err, err_cap, "bad arrow record batch compression");
        return 0;
    }
    if (cpresent) {
        set_err(err, err_cap, "compressed arrow record batches unsupported");
        return 0;
    }
    out->nodes = npresent ? meta + ndata : NULL;
    out->n_nodes = (int32_t)nn;
    out->buffers = bpresent ? meta + bdata : NULL;
    out->n_buffers = (int32_t)bn;
    out->body = body;
    out->body_len = body_len;
    out->nrows = nrows;
    return 1;
}

static const arrow_field *find_dict_field(const arrow_file *f, int64_t dict_id) {
    for (int32_t i = 0; i < f->n_fields; i++) {
        if (f->fields[i].dict_id == dict_id) return &f->fields[i];
    }
    return NULL;
}

static int parse_dictionary_batch(const uint8_t *meta, size_t meta_len, size_t db_table,
                                  const uint8_t *body, int64_t body_len, arrow_file *out,
                                  char *err, size_t err_cap) {
    int64_t id = 0;
    if (!fb_i64(meta, meta_len, db_table, 0, &id, 0)) {
        set_err(err, err_cap, "bad dictionary batch id");
        return 0;
    }
    size_t rb_table = 0;
    int rb_present = 0;
    if (!fb_table_field(meta, meta_len, db_table, 1, &rb_table, &rb_present) ||
        !rb_present) {
        set_err(err, err_cap, "missing dictionary batch data");
        return 0;
    }
    uint8_t is_delta = 0;
    if (!fb_u8(meta, meta_len, db_table, 2, &is_delta, 0)) {
        set_err(err, err_cap, "bad dictionary batch isDelta");
        return 0;
    }
    if (is_delta) {
        set_err(err, err_cap, "delta dictionary batches unsupported");
        return 0;
    }
    arrow_batch rb;
    if (!parse_record_batch(meta, meta_len, rb_table, body, body_len, &rb, err, err_cap)) {
        return 0;
    }
    const arrow_field *vf = find_dict_field(out, id);
    if (!vf) {
        set_err(err, err_cap, "dictionary id %lld not referenced by schema",
                (long long)id);
        return 0;
    }
    if (rb.n_buffers < 3) {
        set_err(err, err_cap, "dictionary batch has too few buffers");
        return 0;
    }
    int64_t off_len = 0, data_len = 0;
    int64_t off_off = rd_i64(rb.buffers + 16);
    int64_t dat_off = rd_i64(rb.buffers + 32);
    off_len = rd_i64(rb.buffers + 24);
    data_len = rd_i64(rb.buffers + 40);
    if (off_off < 0 || dat_off < 0 || off_len < 0 || data_len < 0 ||
        off_off > rb.body_len || off_len > rb.body_len - off_off ||
        dat_off > rb.body_len || data_len > rb.body_len - dat_off) {
        set_err(err, err_cap, "dictionary batch buffers out of range");
        return 0;
    }
    dict_entry *d = (dict_entry *)realloc(out->dicts,
                                          (size_t)(out->n_dicts + 1) * sizeof(dict_entry));
    if (!d) {
        set_err(err, err_cap, "out of memory");
        return 0;
    }
    out->dicts = d;
    dict_entry *e = &out->dicts[out->n_dicts++];
    memset(e, 0, sizeof(*e));
    e->id = id;
    e->type_kind = vf->type_kind;
    e->offsets = rb.body + off_off;
    e->offsets_len = off_len;
    e->offsets_is_64 = (vf->type_kind == ARROW_LARGE_UTF8 ||
                        vf->type_kind == ARROW_LARGE_BINARY);
    e->data = rb.body + dat_off;
    e->data_len = data_len;
    e->n_values = rb.nrows;
    return 1;
}

static int arrow_parse(const uint8_t *data, size_t size, arrow_file *out, char *err,
                       size_t err_cap) {
    memset(out, 0, sizeof(*out));
    out->data = data;
    out->size = size;
    if (size < 18 || memcmp(data, "ARROW1", 6) != 0 ||
        memcmp(data + size - 6, "ARROW1", 6) != 0) {
        set_err(err, err_cap, "not an Arrow IPC file");
        return 0;
    }
    int32_t footer_len = rd_i32(data + size - 10);
    if (footer_len <= 0 || (size_t)footer_len > size - 18) {
        set_err(err, err_cap, "bad Arrow footer length");
        return 0;
    }
    size_t footer_off = size - 10 - (size_t)footer_len;
    const uint8_t *fb = data + footer_off;
    size_t fb_len = (size_t)footer_len;
    size_t root = 0;
    if (!fb_root(fb, fb_len, &root)) {
        set_err(err, err_cap, "bad Arrow footer flatbuffer");
        return 0;
    }
    size_t schema_table = 0;
    int spresent = 0;
    if (!fb_table_field(fb, fb_len, root, 1, &schema_table, &spresent) || !spresent) {
        set_err(err, err_cap, "missing Arrow schema");
        return 0;
    }
    if (!parse_schema(fb, fb_len, schema_table, out, err, err_cap)) return 0;

    size_t ddata = 0;
    uint32_t dn = 0;
    int dpresent = 0;
    if (!fb_vector_field(fb, fb_len, root, 2, 24, &ddata, &dn, &dpresent)) {
        set_err(err, err_cap, "bad Arrow dictionaries vector");
        return 0;
    }
    size_t rdata = 0;
    uint32_t rn = 0;
    int rpresent = 0;
    if (!fb_vector_field(fb, fb_len, root, 3, 24, &rdata, &rn, &rpresent)) {
        set_err(err, err_cap, "bad Arrow recordBatches vector");
        return 0;
    }

    for (uint32_t i = 0; i < dn; i++) {
        const uint8_t *blk = fb + ddata + (size_t)i * 24;
        int64_t off = rd_i64(blk);
        const uint8_t *meta = NULL, *body = NULL;
        size_t meta_len = 0;
        int64_t body_len = 0;
        uint8_t htype = 0;
        size_t htable = 0;
        if (!parse_message(data, size, off, &meta, &meta_len, &body, &body_len, &htype,
                           &htable, err, err_cap)) {
            return 0;
        }
        if (htype != MSG_DICTIONARY_BATCH) {
            set_err(err, err_cap, "expected dictionary batch message");
            return 0;
        }
        if (!parse_dictionary_batch(meta, meta_len, htable, body, body_len, out, err,
                                    err_cap)) {
            return 0;
        }
    }

    out->batches = (arrow_batch *)calloc(rn ? rn : 1, sizeof(arrow_batch));
    if (!out->batches) {
        set_err(err, err_cap, "out of memory");
        return 0;
    }
    out->n_batches = (int32_t)rn;
    int64_t row_offset = 0;
    for (uint32_t i = 0; i < rn; i++) {
        const uint8_t *blk = fb + rdata + (size_t)i * 24;
        int64_t off = rd_i64(blk);
        const uint8_t *meta = NULL, *body = NULL;
        size_t meta_len = 0;
        int64_t body_len = 0;
        uint8_t htype = 0;
        size_t htable = 0;
        if (!parse_message(data, size, off, &meta, &meta_len, &body, &body_len, &htype,
                           &htable, err, err_cap)) {
            return 0;
        }
        if (htype != MSG_RECORD_BATCH) {
            set_err(err, err_cap, "expected record batch message");
            return 0;
        }
        arrow_batch *b = &out->batches[i];
        if (!parse_record_batch(meta, meta_len, htable, body, body_len, b, err,
                                err_cap)) {
            return 0;
        }
        if (b->n_nodes != out->total_nodes || b->n_buffers != out->total_buffers) {
            set_err(err, err_cap,
                    "record batch node/buffer count mismatch (got %d/%d, want %d/%d)",
                    b->n_nodes, b->n_buffers, out->total_nodes, out->total_buffers);
            return 0;
        }
        b->row_offset = row_offset;
        row_offset += b->nrows;
    }
    return 1;
}

static void arrow_free(arrow_file *f) {
    if (f->fields) {
        for (int32_t i = 0; i < f->n_fields; i++) free_field(&f->fields[i]);
        free(f->fields);
    }
    free(f->batches);
    free(f->dicts);
    memset(f, 0, sizeof(*f));
}

struct pod5_reader {
    int fd;
    const uint8_t *data;
    size_t size;
    arrow_file reads;
    arrow_file signal;
    int col_read_id;
    int col_signal;
    int col_read_number;
    int col_start;
    int col_median_before;
    int col_num_samples;
    int col_channel;
    int col_channel32;
    int col_well;
    int col_pore_type;
    int col_cal_offset;
    int col_cal_scale;
    int col_end_reason;
    int col_end_reason_forced;
    int sig_col_read_id;
    int sig_col_signal;
    int sig_col_samples;
    int64_t *sig_batch_starts;
    int64_t total_reads;
    int64_t total_samples;
    uint8_t *scratch;
    size_t scratch_cap;
};

static int find_field(const arrow_file *f, const char *name) {
    for (int32_t i = 0; i < f->n_fields; i++) {
        if (strcmp(f->fields[i].name, name) == 0) return (int)i;
    }
    return -1;
}

static const uint8_t *batch_buffer(const arrow_batch *b, int idx, int64_t *out_len) {
    if (idx < 0 || idx >= b->n_buffers || !b->buffers) return NULL;
    int64_t off = rd_i64(b->buffers + (size_t)idx * 16);
    int64_t len = rd_i64(b->buffers + (size_t)idx * 16 + 8);
    if (off < 0 || len < 0 || off > b->body_len || len > b->body_len - off) return NULL;
    *out_len = len;
    return b->body + off;
}

static int batch_valid(const arrow_batch *b, int buf_idx, int64_t row) {
    int64_t len = 0;
    const uint8_t *p = batch_buffer(b, buf_idx, &len);
    if (!p || len == 0) return 1;
    int64_t byte = row >> 3;
    if (byte < 0 || byte >= len) return 0;
    return (p[byte] >> (row & 7)) & 1;
}

static int read_int_at(const uint8_t *data, int64_t len, int64_t row, int bits,
                       int is_signed, int64_t *out) {
    int64_t esize = bits / 8;
    if (esize <= 0 || esize > 8) return 0;
    int64_t off = row * esize;
    if (off < 0 || off > len || esize > len - off) return 0;
    const uint8_t *p = data + off;
    uint64_t v = 0;
    for (int i = 0; i < esize; i++) v |= (uint64_t)p[i] << (8 * i);
    if (is_signed) {
        if (esize < 8) {
            uint64_t sign = (uint64_t)1 << (esize * 8 - 1);
            if (v & sign) v |= ~(((uint64_t)1 << (esize * 8)) - 1);
        }
        *out = (int64_t)v;
    } else {
        *out = (int64_t)v;
    }
    return 1;
}

static int read_float_at(const uint8_t *data, int64_t len, int64_t row, int precision,
                         float *out) {
    if (precision == 1) {
        int64_t off = row * 4;
        if (off < 0 || off > len || 4 > len - off) return 0;
        uint32_t bits = rd_u32(data + off);
        float f;
        memcpy(&f, &bits, 4);
        *out = f;
        return 1;
    }
    if (precision == 2) {
        int64_t off = row * 8;
        if (off < 0 || off > len || 8 > len - off) return 0;
        uint64_t bits = rd_u64(data + off);
        double d;
        memcpy(&d, &bits, 8);
        *out = (float)d;
        return 1;
    }
    if (precision == 0) {
        int64_t off = row * 2;
        if (off < 0 || off > len || 2 > len - off) return 0;
        uint16_t h = rd_u16(data + off);
        uint32_t sign = (uint32_t)(h & 0x8000) << 16;
        uint32_t exp = (h >> 10) & 0x1f;
        uint32_t mant = h & 0x3ff;
        uint32_t bits;
        if (exp == 0) {
            if (mant == 0) {
                bits = sign;
            } else {
                exp = 127 - 15 + 1;
                while ((mant & 0x400) == 0) {
                    mant <<= 1;
                    exp--;
                }
                mant &= 0x3ff;
                bits = sign | (exp << 23) | (mant << 13);
            }
        } else if (exp == 31) {
            bits = sign | 0x7f800000u | (mant << 13);
        } else {
            bits = sign | ((exp + 127 - 15) << 23) | (mant << 13);
        }
        float f;
        memcpy(&f, &bits, 4);
        *out = f;
        return 1;
    }
    return 0;
}

static const arrow_batch *find_batch(const arrow_file *f, int64_t row_index) {
    for (int32_t i = 0; i < f->n_batches; i++) {
        const arrow_batch *b = &f->batches[i];
        if (row_index >= b->row_offset && row_index < b->row_offset + b->nrows) return b;
    }
    return NULL;
}

static int dict_string(const arrow_file *f, int64_t dict_id, int64_t index,
                       const uint8_t **out, size_t *out_len) {
    const dict_entry *d = NULL;
    for (int32_t i = 0; i < f->n_dicts; i++) {
        if (f->dicts[i].id == dict_id) {
            d = &f->dicts[i];
            break;
        }
    }
    if (!d || index < 0 || index >= d->n_values) return 0;
    int64_t o0, o1;
    if (d->offsets_is_64) {
        if (!read_int_at(d->offsets, d->offsets_len, index, 64, 1, &o0) ||
            !read_int_at(d->offsets, d->offsets_len, index + 1, 64, 1, &o1)) {
            return 0;
        }
    } else {
        if (!read_int_at(d->offsets, d->offsets_len, index, 32, 1, &o0) ||
            !read_int_at(d->offsets, d->offsets_len, index + 1, 32, 1, &o1)) {
            return 0;
        }
    }
    if (o0 < 0 || o1 < o0 || o1 > d->data_len) return 0;
    *out = d->data + o0;
    *out_len = (size_t)(o1 - o0);
    return 1;
}

static int read_dict_index(const arrow_field *fld, const arrow_batch *b, int64_t row,
                           int64_t *out_index) {
    if (!batch_valid(b, fld->buffer_index, row)) return 0;
    int64_t len = 0;
    const uint8_t *data = batch_buffer(b, fld->buffer_index + 1, &len);
    if (!data) return 0;
    return read_int_at(data, len, row, fld->dict_index_bits, fld->dict_index_signed,
                       out_index);
}

static int read_uint_col(const arrow_field *fld, const arrow_batch *b, int64_t row,
                         int64_t *out) {
    if (!batch_valid(b, fld->buffer_index, row)) return 0;
    int64_t len = 0;
    const uint8_t *data = batch_buffer(b, fld->buffer_index + 1, &len);
    if (!data) return 0;
    return read_int_at(data, len, row, fld->type_bits, fld->type_signed, out);
}

static int read_float_col(const arrow_field *fld, const arrow_batch *b, int64_t row,
                          float *out) {
    if (!batch_valid(b, fld->buffer_index, row)) return 0;
    int64_t len = 0;
    const uint8_t *data = batch_buffer(b, fld->buffer_index + 1, &len);
    if (!data) return 0;
    return read_float_at(data, len, row, fld->float_precision, out);
}

static int read_bool_col(const arrow_field *fld, const arrow_batch *b, int64_t row,
                         int *out) {
    if (!batch_valid(b, fld->buffer_index, row)) return 0;
    int64_t len = 0;
    const uint8_t *data = batch_buffer(b, fld->buffer_index + 1, &len);
    if (!data) return 0;
    int64_t byte = row >> 3;
    if (byte < 0 || byte >= len) return 0;
    *out = (data[byte] >> (row & 7)) & 1;
    return 1;
}

static int read_fixed_binary(const arrow_field *fld, const arrow_batch *b, int64_t row,
                             const uint8_t **out) {
    if (fld->fixed_size <= 0) return 0;
    if (!batch_valid(b, fld->buffer_index, row)) return 0;
    int64_t len = 0;
    const uint8_t *data = batch_buffer(b, fld->buffer_index + 1, &len);
    if (!data) return 0;
    int64_t off = row * fld->fixed_size;
    if (off < 0 || off > len || fld->fixed_size > len - off) return 0;
    *out = data + off;
    return 1;
}

static int read_signal_list(const arrow_file *f, int col, const arrow_batch *b,
                            int64_t row, const uint8_t **out_child_data,
                            int64_t *out_child_len, int64_t *out_start,
                            int64_t *out_count) {
    const arrow_field *fld = &f->fields[col];
    if (fld->type_kind != ARROW_LIST && fld->type_kind != ARROW_LARGE_LIST) return 0;
    if (fld->n_children != 1) return 0;
    const arrow_field *child = &fld->children[0];
    if (child->dict_id >= 0 || child->type_kind != ARROW_INT) return 0;
    if (!batch_valid(b, fld->buffer_index, row)) return 0;
    int64_t off_len = 0;
    const uint8_t *off_data = batch_buffer(b, fld->buffer_index + 1, &off_len);
    if (!off_data) return 0;
    int64_t o0, o1;
    int bits = (fld->type_kind == ARROW_LARGE_LIST) ? 64 : 32;
    if (!read_int_at(off_data, off_len, row, bits, 1, &o0) ||
        !read_int_at(off_data, off_len, row + 1, bits, 1, &o1)) {
        return 0;
    }
    int64_t child_len = 0;
    const uint8_t *child_data = batch_buffer(b, child->buffer_index + 1, &child_len);
    if (!child_data) return 0;
    int64_t child_count = child_len / (child->type_bits / 8);
    if (o0 < 0 || o1 < o0 || o1 > child_count) return 0;
    *out_child_data = child_data;
    *out_child_len = child_len;
    *out_start = o0;
    *out_count = o1 - o0;
    return 1;
}

static int read_signal_row_count(pod5_reader *r, int64_t sig_row, int64_t *out_batch,
                                 int64_t *out_row) {
    if (sig_row < 0 || sig_row >= r->sig_batch_starts[r->signal.n_batches]) return 0;
    int32_t lo = 0, hi = r->signal.n_batches - 1;
    while (lo < hi) {
        int32_t mid = lo + (hi - lo + 1) / 2;
        if (r->sig_batch_starts[mid] <= sig_row) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    *out_batch = lo;
    *out_row = sig_row - r->sig_batch_starts[lo];
    return 1;
}

static int signal_row_samples(pod5_reader *r, int64_t sig_row, int64_t *out_samples,
                              int64_t *out_batch, int64_t *out_row) {
    int64_t bi = 0, row = 0;
    if (!read_signal_row_count(r, sig_row, &bi, &row)) return 0;
    const arrow_batch *b = &r->signal.batches[bi];
    const arrow_field *fld = &r->signal.fields[r->sig_col_samples];
    int64_t v = 0;
    if (!read_uint_col(fld, b, row, &v) || v < 0) return 0;
    *out_samples = v;
    if (out_batch) *out_batch = bi;
    if (out_row) *out_row = row;
    return 1;
}

static int read_meta_internal(pod5_reader *r, int64_t index, pod5_read_meta *out,
                              char *err, size_t err_cap) {
    if (index < 0 || index >= r->total_reads) {
        set_err(err, err_cap, "read index %lld out of range", (long long)index);
        return 0;
    }
    const arrow_batch *b = find_batch(&r->reads, index);
    if (!b) {
        set_err(err, err_cap, "read batch not found");
        return 0;
    }
    int64_t row = index - b->row_offset;
    memset(out, 0, sizeof(*out));
    const arrow_field *fld;
    const uint8_t *rid = NULL;
    fld = &r->reads.fields[r->col_read_id];
    if (!read_fixed_binary(fld, b, row, &rid) || fld->fixed_size != 16) {
        set_err(err, err_cap, "bad read_id at read %lld", (long long)index);
        return 0;
    }
    memcpy(out->read_id, rid, 16);

    int64_t v = 0;
    if (r->col_channel32 >= 0) {
        fld = &r->reads.fields[r->col_channel32];
        if (!read_uint_col(fld, b, row, &v) || v < 0 || v > 65535) {
            set_err(err, err_cap, "bad channel_32bit at read %lld", (long long)index);
            return 0;
        }
        out->channel = (uint16_t)v;
    } else {
        fld = &r->reads.fields[r->col_channel];
        if (!read_uint_col(fld, b, row, &v) || v < 0 || v > 65535) {
            set_err(err, err_cap, "bad channel at read %lld", (long long)index);
            return 0;
        }
        out->channel = (uint16_t)v;
    }
    fld = &r->reads.fields[r->col_well];
    if (!read_uint_col(fld, b, row, &v) || v < 0 || v > 255) {
        set_err(err, err_cap, "bad well at read %lld", (long long)index);
        return 0;
    }
    out->well = (uint8_t)v;

    fld = &r->reads.fields[r->col_pore_type];
    int64_t di = 0;
    if (!read_dict_index(fld, b, row, &di)) {
        set_err(err, err_cap, "bad pore_type index at read %lld", (long long)index);
        return 0;
    }
    const uint8_t *s = NULL;
    size_t sl = 0;
    if (!dict_string(&r->reads, fld->dict_id, di, &s, &sl)) {
        set_err(err, err_cap, "bad pore_type dictionary at read %lld", (long long)index);
        return 0;
    }
    out->pore_type = (sl == 7 && memcmp(s, "not_set", 7) == 0) ? 0 : 1;

    fld = &r->reads.fields[r->col_end_reason];
    if (!read_dict_index(fld, b, row, &di)) {
        set_err(err, err_cap, "bad end_reason index at read %lld", (long long)index);
        return 0;
    }
    if (!dict_string(&r->reads, fld->dict_id, di, &s, &sl)) {
        set_err(err, err_cap, "bad end_reason dictionary at read %lld",
                (long long)index);
        return 0;
    }
    {
        static const char *names[] = {
            "unknown", "mux_change", "unblock_mux_change",
            "data_service_unblock_mux_change", "signal_positive", "signal_negative",
            "api_request", "device_data_error", "analysis_config_change", "paused"};
        int er = -1;
        for (int i = 0; i < 10; i++) {
            if (strlen(names[i]) == sl && memcmp(names[i], s, sl) == 0) {
                er = i;
                break;
            }
        }
        if (er < 0) {
            if (di >= 0 && di <= 255) {
                er = (int)di;
            } else {
                set_err(err, err_cap, "unknown end_reason at read %lld",
                        (long long)index);
                return 0;
            }
        }
        out->end_reason = (uint8_t)er;
    }

    int forced = 0;
    fld = &r->reads.fields[r->col_end_reason_forced];
    if (!read_bool_col(fld, b, row, &forced)) {
        set_err(err, err_cap, "bad end_reason_forced at read %lld", (long long)index);
        return 0;
    }
    out->forced = (uint8_t)(forced ? 1 : 0);

    fld = &r->reads.fields[r->col_read_number];
    if (!read_uint_col(fld, b, row, &v) || v < 0 || v > 0x7FFFFFFFll) {
        set_err(err, err_cap, "bad read_number at read %lld", (long long)index);
        return 0;
    }
    out->read_number = (int32_t)v;

    fld = &r->reads.fields[r->col_start];
    if (!read_uint_col(fld, b, row, &v) || v < 0) {
        set_err(err, err_cap, "bad start_sample at read %lld", (long long)index);
        return 0;
    }
    out->start_sample = (int64_t)v;

    fld = &r->reads.fields[r->col_cal_offset];
    if (!read_float_col(fld, b, row, &out->offset)) {
        set_err(err, err_cap, "bad calibration_offset at read %lld", (long long)index);
        return 0;
    }
    fld = &r->reads.fields[r->col_cal_scale];
    if (!read_float_col(fld, b, row, &out->scale)) {
        set_err(err, err_cap, "bad calibration_scale at read %lld", (long long)index);
        return 0;
    }
    fld = &r->reads.fields[r->col_median_before];
    if (!read_float_col(fld, b, row, &out->median_before)) {
        set_err(err, err_cap, "bad median_before at read %lld", (long long)index);
        return 0;
    }
    out->reserved = 0.0f;

    fld = &r->reads.fields[r->col_num_samples];
    if (!read_uint_col(fld, b, row, &v) || v < 0 || v > 0xFFFFFFFFll) {
        set_err(err, err_cap, "bad num_samples at read %lld", (long long)index);
        return 0;
    }
    out->n_samples = (uint32_t)v;

    const uint8_t *child_data = NULL;
    int64_t child_len = 0, start = 0, count = 0;
    if (!read_signal_list(&r->reads, r->col_signal, b, row, &child_data, &child_len,
                          &start, &count)) {
        set_err(err, err_cap, "bad signal list at read %lld", (long long)index);
        return 0;
    }
    out->signal_rows = (uint32_t)count;
    return 1;
}

static int vbz_decode_into(const uint8_t *comp, size_t comp_len, int16_t *out,
                           size_t n_samples, uint8_t *scratch, size_t scratch_cap,
                           char *err, size_t err_cap) {
    if (n_samples == 0) return 1;
    size_t key_len = (n_samples + 7) / 8;
    size_t max_payload = key_len + 2 * n_samples;
    if (scratch_cap < max_payload) {
        set_err(err, err_cap, "vbz scratch buffer too small");
        return 0;
    }
    size_t d = ZSTD_decompress(scratch, max_payload, comp, comp_len);
    if (ZSTD_isError(d)) {
        set_err(err, err_cap, "zstd decompress failed: %s", ZSTD_getErrorName(d));
        return 0;
    }
    if (d < key_len) {
        set_err(err, err_cap, "vbz payload too short (%zu < %zu)", d, key_len);
        return 0;
    }
    const uint8_t *keys = scratch;
    const uint8_t *data = scratch + key_len;
    size_t data_len = d - key_len;
    size_t pos = 0;
    uint16_t prev = 0;
    for (size_t i = 0; i < n_samples; i++) {
        uint8_t k = (uint8_t)((keys[i >> 3] >> (i & 7)) & 1);
        uint32_t z;
        if (k == 0) {
            if (pos >= data_len) {
                set_err(err, err_cap, "vbz data truncated");
                return 0;
            }
            z = data[pos++];
        } else {
            if (pos + 2 > data_len) {
                set_err(err, err_cap, "vbz data truncated");
                return 0;
            }
            z = (uint32_t)data[pos] | ((uint32_t)data[pos + 1] << 8);
            pos += 2;
        }
        uint16_t delta = (uint16_t)((z >> 1) ^ (0u - (z & 1u)));
        prev = (uint16_t)(prev + delta);
        out[i] = (int16_t)prev;
    }
    return 1;
}

static int read_signal_internal(pod5_reader *r, int64_t index, int16_t *out,
                                size_t out_cap, int64_t *out_written, char *err,
                                size_t err_cap) {
    if (index < 0 || index >= r->total_reads) {
        set_err(err, err_cap, "read index %lld out of range", (long long)index);
        return 0;
    }
    const arrow_batch *b = find_batch(&r->reads, index);
    if (!b) {
        set_err(err, err_cap, "read batch not found");
        return 0;
    }
    int64_t row = index - b->row_offset;
    const uint8_t *child_data = NULL;
    int64_t child_len = 0, start = 0, count = 0;
    if (!read_signal_list(&r->reads, r->col_signal, b, row, &child_data, &child_len,
                          &start, &count)) {
        set_err(err, err_cap, "bad signal list at read %lld", (long long)index);
        return 0;
    }
    int64_t expected = 0;
    {
        const arrow_field *fld = &r->reads.fields[r->col_num_samples];
        if (!read_uint_col(fld, b, row, &expected) || expected < 0) {
            set_err(err, err_cap, "bad num_samples at read %lld", (long long)index);
            return 0;
        }
    }
    if (out && out_cap < (size_t)expected) {
        set_err(err, err_cap, "signal buffer too small (%zu < %lld)", out_cap,
                (long long)expected);
        return 0;
    }
    int64_t written = 0;
    for (int64_t j = 0; j < count; j++) {
        int64_t sig_row = 0;
        if (!read_int_at(child_data, child_len, start + j, 64, 0, &sig_row)) {
            set_err(err, err_cap, "bad signal row index at read %lld",
                    (long long)index);
            return 0;
        }
        int64_t samples = 0, bi = 0, srow = 0;
        if (!signal_row_samples(r, sig_row, &samples, &bi, &srow)) {
            set_err(err, err_cap, "bad signal row %lld at read %lld",
                    (long long)sig_row, (long long)index);
            return 0;
        }
        if (out && written + samples > (int64_t)out_cap) {
            set_err(err, err_cap, "signal buffer overflow at read %lld",
                    (long long)index);
            return 0;
        }
        const arrow_batch *sb = &r->signal.batches[bi];
        const arrow_field *sf = &r->signal.fields[r->sig_col_signal];
        if (sf->type_kind == ARROW_LARGE_BINARY) {
            int64_t off_len = 0, dat_len = 0;
            const uint8_t *off_data = batch_buffer(sb, sf->buffer_index + 1, &off_len);
            const uint8_t *dat_data = batch_buffer(sb, sf->buffer_index + 2, &dat_len);
            if (!off_data || !dat_data) {
                set_err(err, err_cap, "bad signal blob buffers");
                return 0;
            }
            int64_t o0 = 0, o1 = 0;
            if (!read_int_at(off_data, off_len, srow, 64, 1, &o0) ||
                !read_int_at(off_data, off_len, srow + 1, 64, 1, &o1) || o0 < 0 ||
                o1 < o0 || o1 > dat_len) {
                set_err(err, err_cap, "bad signal blob offsets");
                return 0;
            }
            const uint8_t *blob = dat_data + o0;
            size_t blob_len = (size_t)(o1 - o0);
            if (out) {
                if (blob_len >= 4 && blob[0] == 0x28 && blob[1] == 0xb5 &&
                    blob[2] == 0x2f && blob[3] == 0xfd) {
                    if (!vbz_decode_into(blob, blob_len, out + written, (size_t)samples,
                                         r->scratch, r->scratch_cap, err, err_cap)) {
                        return 0;
                    }
                } else if ((int64_t)blob_len == samples * 2) {
                    for (int64_t k = 0; k < samples; k++) {
                        out[written + k] = (int16_t)rd_u16(blob + k * 2);
                    }
                } else {
                    set_err(err, err_cap, "unsupported signal blob encoding");
                    return 0;
                }
            }
        } else if (sf->type_kind == ARROW_LARGE_LIST || sf->type_kind == ARROW_LIST) {
            if (sf->n_children != 1) {
                set_err(err, err_cap, "bad uncompressed signal list");
                return 0;
            }
            const arrow_field *child = &sf->children[0];
            int64_t off_len = 0;
            const uint8_t *off_data = batch_buffer(sb, sf->buffer_index + 1, &off_len);
            int64_t dat_len = 0;
            const uint8_t *dat_data = batch_buffer(sb, child->buffer_index + 1, &dat_len);
            if (!off_data || !dat_data) {
                set_err(err, err_cap, "bad uncompressed signal buffers");
                return 0;
            }
            int bits = (sf->type_kind == ARROW_LARGE_LIST) ? 64 : 32;
            int64_t o0 = 0, o1 = 0;
            if (!read_int_at(off_data, off_len, srow, bits, 1, &o0) ||
                !read_int_at(off_data, off_len, srow + 1, bits, 1, &o1) || o0 < 0 ||
                o1 < o0 || o1 - o0 != samples) {
                set_err(err, err_cap, "bad uncompressed signal offsets");
                return 0;
            }
            if (out) {
                int64_t esize = child->type_bits / 8;
                if (esize != 2 || o0 * esize > dat_len ||
                    samples * esize > dat_len - o0 * esize) {
                    set_err(err, err_cap, "bad uncompressed signal data");
                    return 0;
                }
                for (int64_t k = 0; k < samples; k++) {
                    out[written + k] = (int16_t)rd_u16(dat_data + (o0 + k) * 2);
                }
            }
        } else {
            set_err(err, err_cap, "unsupported signal column type");
            return 0;
        }
        written += samples;
    }
    if (written != expected) {
        set_err(err, err_cap, "signal sample count mismatch at read %lld (%lld != %lld)",
                (long long)index, (long long)written, (long long)expected);
        return 0;
    }
    *out_written = written;
    return 1;
}

static int map_file(const char *path, int *out_fd, const uint8_t **out_data,
                    size_t *out_size, char *err, size_t err_cap) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        set_err(err, err_cap, "open %s: %s", path, strerror(errno));
        return 0;
    }
    struct stat st;
    if (fstat(fd, &st) != 0) {
        set_err(err, err_cap, "fstat %s: %s", path, strerror(errno));
        close(fd);
        return 0;
    }
    if (st.st_size <= 0) {
        set_err(err, err_cap, "empty file %s", path);
        close(fd);
        return 0;
    }
    void *p = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (p == MAP_FAILED) {
        set_err(err, err_cap, "mmap %s: %s", path, strerror(errno));
        close(fd);
        return 0;
    }
    *out_fd = fd;
    *out_data = (const uint8_t *)p;
    *out_size = (size_t)st.st_size;
    return 1;
}

static int parse_pod5_footer(const uint8_t *data, size_t size, int64_t *reads_off,
                             int64_t *reads_len, int64_t *signal_off,
                             int64_t *signal_len, char *err, size_t err_cap) {
    if (size < 64) {
        set_err(err, err_cap, "file too small for POD5");
        return 0;
    }
    if (memcmp(data, POD5_MAGIC, 8) != 0 || memcmp(data + size - 8, POD5_MAGIC, 8) != 0) {
        set_err(err, err_cap, "bad POD5 signature");
        return 0;
    }
    const uint8_t *marker = data + 8;
    if (memcmp(data + size - 24, marker, 16) != 0) {
        set_err(err, err_cap, "POD5 section marker mismatch");
        return 0;
    }
    int64_t footer_len = rd_i64(data + size - 32);
    if (footer_len <= 0 || (uint64_t)footer_len > (uint64_t)size - 64) {
        set_err(err, err_cap, "bad POD5 footer length");
        return 0;
    }
    size_t footer_off = size - 32 - (size_t)footer_len;
    if (memcmp(data + footer_off - 8, FOOTER_MAGIC, 8) != 0) {
        set_err(err, err_cap, "bad POD5 footer magic");
        return 0;
    }
    if (memcmp(data + footer_off - 24, marker, 16) != 0) {
        set_err(err, err_cap, "POD5 footer section marker mismatch");
        return 0;
    }
    const uint8_t *fb = data + footer_off;
    size_t fb_len = (size_t)footer_len;
    size_t root = 0;
    if (!fb_root(fb, fb_len, &root)) {
        set_err(err, err_cap, "bad POD5 footer flatbuffer");
        return 0;
    }
    size_t cdata = 0;
    uint32_t cn = 0;
    int cpresent = 0;
    if (!fb_vector_field(fb, fb_len, root, 3, 4, &cdata, &cn, &cpresent) || !cpresent) {
        set_err(err, err_cap, "bad POD5 footer contents");
        return 0;
    }
    int found_reads = 0, found_signal = 0;
    for (uint32_t i = 0; i < cn; i++) {
        size_t ep = cdata + (size_t)i * 4;
        if (!fb_ok(fb_len, ep, 4)) {
            set_err(err, err_cap, "bad POD5 footer entry");
            return 0;
        }
        size_t t = ep + rd_u32(fb + ep);
        if (t >= fb_len) {
            set_err(err, err_cap, "bad POD5 footer entry table");
            return 0;
        }
        int64_t off = 0, len = 0;
        int16_t fmt = 0, ct = 0;
        if (!fb_i64(fb, fb_len, t, 0, &off, 0) || !fb_i64(fb, fb_len, t, 1, &len, 0) ||
            !fb_i16(fb, fb_len, t, 2, &fmt, 0) || !fb_i16(fb, fb_len, t, 3, &ct, 0)) {
            set_err(err, err_cap, "bad POD5 footer entry fields");
            return 0;
        }
        if (off < 24 || len <= 0 || (uint64_t)off > (uint64_t)size ||
            (uint64_t)len > (uint64_t)size - (uint64_t)off) {
            set_err(err, err_cap, "POD5 embedded file out of range");
            return 0;
        }
        if (ct == POD5_CONTENT_READS) {
            *reads_off = off;
            *reads_len = len;
            found_reads = 1;
        } else if (ct == POD5_CONTENT_SIGNAL) {
            *signal_off = off;
            *signal_len = len;
            found_signal = 1;
        }
    }
    if (!found_reads || !found_signal) {
        set_err(err, err_cap, "POD5 missing reads or signal table");
        return 0;
    }
    return 1;
}

static int validate_reads_schema(pod5_reader *r, char *err, size_t err_cap) {
    arrow_file *f = &r->reads;
    r->col_read_id = find_field(f, "read_id");
    r->col_signal = find_field(f, "signal");
    r->col_read_number = find_field(f, "read_number");
    r->col_start = find_field(f, "start");
    r->col_median_before = find_field(f, "median_before");
    r->col_num_samples = find_field(f, "num_samples");
    r->col_channel = find_field(f, "channel");
    r->col_channel32 = find_field(f, "channel_32bit");
    r->col_well = find_field(f, "well");
    r->col_pore_type = find_field(f, "pore_type");
    r->col_cal_offset = find_field(f, "calibration_offset");
    r->col_cal_scale = find_field(f, "calibration_scale");
    r->col_end_reason = find_field(f, "end_reason");
    r->col_end_reason_forced = find_field(f, "end_reason_forced");
    if (r->col_read_id < 0 || r->col_signal < 0 || r->col_read_number < 0 ||
        r->col_start < 0 || r->col_median_before < 0 || r->col_num_samples < 0 ||
        (r->col_channel < 0 && r->col_channel32 < 0) || r->col_well < 0 ||
        r->col_pore_type < 0 || r->col_cal_offset < 0 || r->col_cal_scale < 0 ||
        r->col_end_reason < 0 || r->col_end_reason_forced < 0) {
        set_err(err, err_cap, "reads table missing required columns");
        return 0;
    }
    const arrow_field *fld = &f->fields[r->col_read_id];
    if (fld->type_kind != ARROW_FIXED_SIZE_BINARY || fld->fixed_size != 16) {
        set_err(err, err_cap, "reads.read_id must be fixed_size_binary[16]");
        return 0;
    }
    fld = &f->fields[r->col_signal];
    if (fld->type_kind != ARROW_LIST && fld->type_kind != ARROW_LARGE_LIST) {
        set_err(err, err_cap, "reads.signal must be a list");
        return 0;
    }
    if (fld->n_children != 1 || fld->children[0].type_kind != ARROW_INT ||
        fld->children[0].type_bits != 64 || fld->children[0].dict_id >= 0) {
        set_err(err, err_cap, "reads.signal must be list<uint64>");
        return 0;
    }
    fld = &f->fields[r->col_pore_type];
    if (fld->dict_id < 0 || fld->type_kind != ARROW_UTF8) {
        set_err(err, err_cap, "reads.pore_type must be dictionary<utf8>");
        return 0;
    }
    fld = &f->fields[r->col_end_reason];
    if (fld->dict_id < 0 || fld->type_kind != ARROW_UTF8) {
        set_err(err, err_cap, "reads.end_reason must be dictionary<utf8>");
        return 0;
    }
    fld = &f->fields[r->col_end_reason_forced];
    if (fld->type_kind != ARROW_BOOL) {
        set_err(err, err_cap, "reads.end_reason_forced must be bool");
        return 0;
    }
    return 1;
}

static int validate_signal_schema(pod5_reader *r, char *err, size_t err_cap) {
    arrow_file *f = &r->signal;
    r->sig_col_read_id = find_field(f, "read_id");
    r->sig_col_signal = find_field(f, "signal");
    r->sig_col_samples = find_field(f, "samples");
    if (r->sig_col_read_id < 0 || r->sig_col_signal < 0 || r->sig_col_samples < 0) {
        set_err(err, err_cap, "signal table missing required columns");
        return 0;
    }
    const arrow_field *fld = &f->fields[r->sig_col_signal];
    if (fld->type_kind == ARROW_LARGE_BINARY) {
        /* VBZ or raw large_binary */
    } else if (fld->type_kind == ARROW_LARGE_LIST || fld->type_kind == ARROW_LIST) {
        if (fld->n_children != 1 || fld->children[0].type_kind != ARROW_INT ||
            fld->children[0].type_bits != 16) {
            set_err(err, err_cap, "uncompressed signal list must hold int16");
            return 0;
        }
    } else {
        set_err(err, err_cap, "unsupported signal column type %u", fld->type_kind);
        return 0;
    }
    return 1;
}

pod5_reader *pod5_open(const char *path, char *err, size_t err_cap) {
    pod5_reader *r = (pod5_reader *)calloc(1, sizeof(pod5_reader));
    if (!r) {
        set_err(err, err_cap, "out of memory");
        return NULL;
    }
    r->fd = -1;
    r->col_channel32 = -1;
    if (!map_file(path, &r->fd, &r->data, &r->size, err, err_cap)) {
        free(r);
        return NULL;
    }
    int64_t reads_off = 0, reads_len = 0, signal_off = 0, signal_len = 0;
    if (!parse_pod5_footer(r->data, r->size, &reads_off, &reads_len, &signal_off,
                           &signal_len, err, err_cap)) {
        pod5_close(r);
        return NULL;
    }
    if (!arrow_parse(r->data + reads_off, (size_t)reads_len, &r->reads, err, err_cap)) {
        pod5_close(r);
        return NULL;
    }
    if (!arrow_parse(r->data + signal_off, (size_t)signal_len, &r->signal, err,
                     err_cap)) {
        pod5_close(r);
        return NULL;
    }
    if (!validate_reads_schema(r, err, err_cap) ||
        !validate_signal_schema(r, err, err_cap)) {
        pod5_close(r);
        return NULL;
    }
    r->total_reads = 0;
    for (int32_t i = 0; i < r->reads.n_batches; i++) {
        r->total_reads += r->reads.batches[i].nrows;
    }
    r->sig_batch_starts =
        (int64_t *)calloc((size_t)r->signal.n_batches + 1, sizeof(int64_t));
    if (!r->sig_batch_starts) {
        set_err(err, err_cap, "out of memory");
        pod5_close(r);
        return NULL;
    }
    int64_t acc = 0;
    for (int32_t i = 0; i < r->signal.n_batches; i++) {
        r->sig_batch_starts[i] = acc;
        acc += r->signal.batches[i].nrows;
    }
    r->sig_batch_starts[r->signal.n_batches] = acc;

    int64_t max_sig_samples = 0;
    for (int32_t bi = 0; bi < r->signal.n_batches; bi++) {
        const arrow_batch *b = &r->signal.batches[bi];
        const arrow_field *fld = &r->signal.fields[r->sig_col_samples];
        for (int64_t row = 0; row < b->nrows; row++) {
            int64_t v = 0;
            if (!read_uint_col(fld, b, row, &v) || v < 0) {
                set_err(err, err_cap, "bad signal samples column");
                pod5_close(r);
                return NULL;
            }
            if (v > max_sig_samples) max_sig_samples = v;
        }
    }
    if (max_sig_samples > 0) {
        size_t key_len = ((size_t)max_sig_samples + 7) / 8;
        size_t need = key_len + 2 * (size_t)max_sig_samples;
        r->scratch = (uint8_t *)malloc(need);
        if (!r->scratch) {
            set_err(err, err_cap, "out of memory");
            pod5_close(r);
            return NULL;
        }
        r->scratch_cap = need;
    }

    r->total_samples = 0;
    for (int64_t i = 0; i < r->total_reads; i++) {
        const arrow_batch *b = find_batch(&r->reads, i);
        if (!b) continue;
        int64_t row = i - b->row_offset;
        int64_t v = 0;
        const arrow_field *fld = &r->reads.fields[r->col_num_samples];
        if (!read_uint_col(fld, b, row, &v) || v < 0) {
            set_err(err, err_cap, "bad num_samples column");
            pod5_close(r);
            return NULL;
        }
        r->total_samples += v;
    }
    return r;
}

void pod5_close(pod5_reader *r) {
    if (!r) return;
    arrow_free(&r->reads);
    arrow_free(&r->signal);
    free(r->sig_batch_starts);
    free(r->scratch);
    if (r->data && r->size) munmap((void *)r->data, r->size);
    if (r->fd >= 0) close(r->fd);
    free(r);
}

uint64_t pod5_num_reads(const pod5_reader *r) {
    return r ? (uint64_t)r->total_reads : 0;
}

uint64_t pod5_num_samples(const pod5_reader *r) {
    return r ? (uint64_t)r->total_samples : 0;
}

int pod5_read_meta_at(pod5_reader *r, uint64_t index, pod5_read_meta *out, char *err,
                      size_t err_cap) {
    if (!r || !out) {
        set_err(err, err_cap, "null argument");
        return -1;
    }
    if (index > (uint64_t)INT64_MAX) {
        set_err(err, err_cap, "read index out of range");
        return -1;
    }
    return read_meta_internal(r, (int64_t)index, out, err, err_cap) ? 0 : -1;
}

int64_t pod5_read_signal_at(pod5_reader *r, uint64_t index, int16_t *out,
                            size_t out_cap, char *err, size_t err_cap) {
    if (!r) {
        set_err(err, err_cap, "null reader");
        return -1;
    }
    if (index > (uint64_t)INT64_MAX) {
        set_err(err, err_cap, "read index out of range");
        return -1;
    }
    int64_t written = 0;
    if (!read_signal_internal(r, (int64_t)index, out, out_cap, &written, err, err_cap)) {
        return -1;
    }
    return written;
}

static void put_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xff);
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xff);
    p[1] = (uint8_t)((v >> 8) & 0xff);
    p[2] = (uint8_t)((v >> 16) & 0xff);
    p[3] = (uint8_t)(v >> 24);
}

static void put_u64(uint8_t *p, uint64_t v) {
    put_u32(p, (uint32_t)v);
    put_u32(p + 4, (uint32_t)(v >> 32));
}

static void put_f32(uint8_t *p, float f) {
    uint32_t bits;
    memcpy(&bits, &f, 4);
    put_u32(p, bits);
}

int64_t pod5_to_ontr(const char *in_path, const char *out_path, uint64_t stride,
                     uint64_t limit, char *err, size_t err_cap) {
    if (stride == 0) {
        set_err(err, err_cap, "stride must be >= 1");
        return -1;
    }
    pod5_reader *r = pod5_open(in_path, err, err_cap);
    if (!r) return -1;
    uint64_t total = (uint64_t)r->total_reads;
    uint64_t selected = (total + stride - 1) / stride;
    if (limit > 0 && limit < selected) selected = limit;
    uint64_t max_samples = 0;
    for (uint64_t k = 0; k < selected; k++) {
        uint64_t idx = k * stride;
        const arrow_batch *b = find_batch(&r->reads, (int64_t)idx);
        if (!b) {
            set_err(err, err_cap, "read batch not found");
            pod5_close(r);
            return -1;
        }
        int64_t row = (int64_t)idx - b->row_offset;
        int64_t v = 0;
        const arrow_field *fld = &r->reads.fields[r->col_num_samples];
        if (!read_uint_col(fld, b, row, &v) || v < 0) {
            set_err(err, err_cap, "bad num_samples at read %llu",
                    (unsigned long long)idx);
            pod5_close(r);
            return -1;
        }
        if ((uint64_t)v > max_samples) max_samples = (uint64_t)v;
    }
    int16_t *sig_buf = NULL;
    if (max_samples > 0) {
        sig_buf = (int16_t *)malloc((size_t)max_samples * sizeof(int16_t));
        if (!sig_buf) {
            set_err(err, err_cap, "out of memory");
            pod5_close(r);
            return -1;
        }
    }
    FILE *f = fopen(out_path, "wb");
    if (!f) {
        set_err(err, err_cap, "open %s for write: %s", out_path, strerror(errno));
        free(sig_buf);
        pod5_close(r);
        return -1;
    }
    char *io_buf = (char *)malloc(1 << 20);
    if (io_buf) setvbuf(f, io_buf, _IOFBF, 1 << 20);
    uint8_t hdr[16];
    memcpy(hdr, "ONTR", 4);
    put_u32(hdr + 4, 1);
    put_u64(hdr + 8, selected);
    int ok = fwrite(hdr, 1, 16, f) == 16;
    uint64_t written_reads = 0;
    for (uint64_t k = 0; ok && k < selected; k++) {
        uint64_t idx = k * stride;
        pod5_read_meta meta;
        if (!read_meta_internal(r, (int64_t)idx, &meta, err, err_cap)) {
            ok = 0;
            break;
        }
        int64_t n = 0;
        if (!read_signal_internal(r, (int64_t)idx, sig_buf, max_samples, &n, err,
                                  err_cap)) {
            ok = 0;
            break;
        }
        if (n != (int64_t)meta.n_samples) {
            set_err(err, err_cap, "sample count mismatch at read %llu",
                    (unsigned long long)idx);
            ok = 0;
            break;
        }
        uint8_t rec[54];
        memcpy(rec, meta.read_id, 16);
        put_u16(rec + 16, meta.channel);
        rec[18] = meta.well;
        rec[19] = meta.pore_type;
        rec[20] = meta.end_reason;
        rec[21] = meta.forced;
        put_u32(rec + 22, (uint32_t)meta.read_number);
        put_u64(rec + 26, (uint64_t)meta.start_sample);
        put_f32(rec + 34, meta.offset);
        put_f32(rec + 38, meta.scale);
        put_f32(rec + 42, meta.median_before);
        put_f32(rec + 46, meta.reserved);
        put_u32(rec + 50, meta.n_samples);
        if (fwrite(rec, 1, 54, f) != 54) {
            ok = 0;
            break;
        }
        if (n > 0) {
            size_t bytes = (size_t)n * 2;
            if (fwrite(sig_buf, 1, bytes, f) != bytes) {
                ok = 0;
                break;
            }
        }
        written_reads++;
    }
    if (fclose(f) != 0) ok = 0;
    if (!ok) {
        if (!err || err[0] == '\0') set_err(err, err_cap, "write failed");
        remove(out_path);
        free(io_buf);
        free(sig_buf);
        pod5_close(r);
        return -1;
    }
    free(io_buf);
    free(sig_buf);
    pod5_close(r);
    return (int64_t)written_reads;
}

static const uint8_t VBZ_SHUF[256][16] = {
    {0,2,4,6,8,10,12,14,0,0,0,0,0,0,0,0},
    {0,1,2,4,6,8,10,12,14,0,0,0,0,0,0,0},
    {0,2,3,4,6,8,10,12,14,0,0,0,0,0,0,0},
    {0,1,2,3,4,6,8,10,12,14,0,0,0,0,0,0},
    {0,2,4,5,6,8,10,12,14,0,0,0,0,0,0,0},
    {0,1,2,4,5,6,8,10,12,14,0,0,0,0,0,0},
    {0,2,3,4,5,6,8,10,12,14,0,0,0,0,0,0},
    {0,1,2,3,4,5,6,8,10,12,14,0,0,0,0,0},
    {0,2,4,6,7,8,10,12,14,0,0,0,0,0,0,0},
    {0,1,2,4,6,7,8,10,12,14,0,0,0,0,0,0},
    {0,2,3,4,6,7,8,10,12,14,0,0,0,0,0,0},
    {0,1,2,3,4,6,7,8,10,12,14,0,0,0,0,0},
    {0,2,4,5,6,7,8,10,12,14,0,0,0,0,0,0},
    {0,1,2,4,5,6,7,8,10,12,14,0,0,0,0,0},
    {0,2,3,4,5,6,7,8,10,12,14,0,0,0,0,0},
    {0,1,2,3,4,5,6,7,8,10,12,14,0,0,0,0},
    {0,2,4,6,8,9,10,12,14,0,0,0,0,0,0,0},
    {0,1,2,4,6,8,9,10,12,14,0,0,0,0,0,0},
    {0,2,3,4,6,8,9,10,12,14,0,0,0,0,0,0},
    {0,1,2,3,4,6,8,9,10,12,14,0,0,0,0,0},
    {0,2,4,5,6,8,9,10,12,14,0,0,0,0,0,0},
    {0,1,2,4,5,6,8,9,10,12,14,0,0,0,0,0},
    {0,2,3,4,5,6,8,9,10,12,14,0,0,0,0,0},
    {0,1,2,3,4,5,6,8,9,10,12,14,0,0,0,0},
    {0,2,4,6,7,8,9,10,12,14,0,0,0,0,0,0},
    {0,1,2,4,6,7,8,9,10,12,14,0,0,0,0,0},
    {0,2,3,4,6,7,8,9,10,12,14,0,0,0,0,0},
    {0,1,2,3,4,6,7,8,9,10,12,14,0,0,0,0},
    {0,2,4,5,6,7,8,9,10,12,14,0,0,0,0,0},
    {0,1,2,4,5,6,7,8,9,10,12,14,0,0,0,0},
    {0,2,3,4,5,6,7,8,9,10,12,14,0,0,0,0},
    {0,1,2,3,4,5,6,7,8,9,10,12,14,0,0,0},
    {0,2,4,6,8,10,11,12,14,0,0,0,0,0,0,0},
    {0,1,2,4,6,8,10,11,12,14,0,0,0,0,0,0},
    {0,2,3,4,6,8,10,11,12,14,0,0,0,0,0,0},
    {0,1,2,3,4,6,8,10,11,12,14,0,0,0,0,0},
    {0,2,4,5,6,8,10,11,12,14,0,0,0,0,0,0},
    {0,1,2,4,5,6,8,10,11,12,14,0,0,0,0,0},
    {0,2,3,4,5,6,8,10,11,12,14,0,0,0,0,0},
    {0,1,2,3,4,5,6,8,10,11,12,14,0,0,0,0},
    {0,2,4,6,7,8,10,11,12,14,0,0,0,0,0,0},
    {0,1,2,4,6,7,8,10,11,12,14,0,0,0,0,0},
    {0,2,3,4,6,7,8,10,11,12,14,0,0,0,0,0},
    {0,1,2,3,4,6,7,8,10,11,12,14,0,0,0,0},
    {0,2,4,5,6,7,8,10,11,12,14,0,0,0,0,0},
    {0,1,2,4,5,6,7,8,10,11,12,14,0,0,0,0},
    {0,2,3,4,5,6,7,8,10,11,12,14,0,0,0,0},
    {0,1,2,3,4,5,6,7,8,10,11,12,14,0,0,0},
    {0,2,4,6,8,9,10,11,12,14,0,0,0,0,0,0},
    {0,1,2,4,6,8,9,10,11,12,14,0,0,0,0,0},
    {0,2,3,4,6,8,9,10,11,12,14,0,0,0,0,0},
    {0,1,2,3,4,6,8,9,10,11,12,14,0,0,0,0},
    {0,2,4,5,6,8,9,10,11,12,14,0,0,0,0,0},
    {0,1,2,4,5,6,8,9,10,11,12,14,0,0,0,0},
    {0,2,3,4,5,6,8,9,10,11,12,14,0,0,0,0},
    {0,1,2,3,4,5,6,8,9,10,11,12,14,0,0,0},
    {0,2,4,6,7,8,9,10,11,12,14,0,0,0,0,0},
    {0,1,2,4,6,7,8,9,10,11,12,14,0,0,0,0},
    {0,2,3,4,6,7,8,9,10,11,12,14,0,0,0,0},
    {0,1,2,3,4,6,7,8,9,10,11,12,14,0,0,0},
    {0,2,4,5,6,7,8,9,10,11,12,14,0,0,0,0},
    {0,1,2,4,5,6,7,8,9,10,11,12,14,0,0,0},
    {0,2,3,4,5,6,7,8,9,10,11,12,14,0,0,0},
    {0,1,2,3,4,5,6,7,8,9,10,11,12,14,0,0},
    {0,2,4,6,8,10,12,13,14,0,0,0,0,0,0,0},
    {0,1,2,4,6,8,10,12,13,14,0,0,0,0,0,0},
    {0,2,3,4,6,8,10,12,13,14,0,0,0,0,0,0},
    {0,1,2,3,4,6,8,10,12,13,14,0,0,0,0,0},
    {0,2,4,5,6,8,10,12,13,14,0,0,0,0,0,0},
    {0,1,2,4,5,6,8,10,12,13,14,0,0,0,0,0},
    {0,2,3,4,5,6,8,10,12,13,14,0,0,0,0,0},
    {0,1,2,3,4,5,6,8,10,12,13,14,0,0,0,0},
    {0,2,4,6,7,8,10,12,13,14,0,0,0,0,0,0},
    {0,1,2,4,6,7,8,10,12,13,14,0,0,0,0,0},
    {0,2,3,4,6,7,8,10,12,13,14,0,0,0,0,0},
    {0,1,2,3,4,6,7,8,10,12,13,14,0,0,0,0},
    {0,2,4,5,6,7,8,10,12,13,14,0,0,0,0,0},
    {0,1,2,4,5,6,7,8,10,12,13,14,0,0,0,0},
    {0,2,3,4,5,6,7,8,10,12,13,14,0,0,0,0},
    {0,1,2,3,4,5,6,7,8,10,12,13,14,0,0,0},
    {0,2,4,6,8,9,10,12,13,14,0,0,0,0,0,0},
    {0,1,2,4,6,8,9,10,12,13,14,0,0,0,0,0},
    {0,2,3,4,6,8,9,10,12,13,14,0,0,0,0,0},
    {0,1,2,3,4,6,8,9,10,12,13,14,0,0,0,0},
    {0,2,4,5,6,8,9,10,12,13,14,0,0,0,0,0},
    {0,1,2,4,5,6,8,9,10,12,13,14,0,0,0,0},
    {0,2,3,4,5,6,8,9,10,12,13,14,0,0,0,0},
    {0,1,2,3,4,5,6,8,9,10,12,13,14,0,0,0},
    {0,2,4,6,7,8,9,10,12,13,14,0,0,0,0,0},
    {0,1,2,4,6,7,8,9,10,12,13,14,0,0,0,0},
    {0,2,3,4,6,7,8,9,10,12,13,14,0,0,0,0},
    {0,1,2,3,4,6,7,8,9,10,12,13,14,0,0,0},
    {0,2,4,5,6,7,8,9,10,12,13,14,0,0,0,0},
    {0,1,2,4,5,6,7,8,9,10,12,13,14,0,0,0},
    {0,2,3,4,5,6,7,8,9,10,12,13,14,0,0,0},
    {0,1,2,3,4,5,6,7,8,9,10,12,13,14,0,0},
    {0,2,4,6,8,10,11,12,13,14,0,0,0,0,0,0},
    {0,1,2,4,6,8,10,11,12,13,14,0,0,0,0,0},
    {0,2,3,4,6,8,10,11,12,13,14,0,0,0,0,0},
    {0,1,2,3,4,6,8,10,11,12,13,14,0,0,0,0},
    {0,2,4,5,6,8,10,11,12,13,14,0,0,0,0,0},
    {0,1,2,4,5,6,8,10,11,12,13,14,0,0,0,0},
    {0,2,3,4,5,6,8,10,11,12,13,14,0,0,0,0},
    {0,1,2,3,4,5,6,8,10,11,12,13,14,0,0,0},
    {0,2,4,6,7,8,10,11,12,13,14,0,0,0,0,0},
    {0,1,2,4,6,7,8,10,11,12,13,14,0,0,0,0},
    {0,2,3,4,6,7,8,10,11,12,13,14,0,0,0,0},
    {0,1,2,3,4,6,7,8,10,11,12,13,14,0,0,0},
    {0,2,4,5,6,7,8,10,11,12,13,14,0,0,0,0},
    {0,1,2,4,5,6,7,8,10,11,12,13,14,0,0,0},
    {0,2,3,4,5,6,7,8,10,11,12,13,14,0,0,0},
    {0,1,2,3,4,5,6,7,8,10,11,12,13,14,0,0},
    {0,2,4,6,8,9,10,11,12,13,14,0,0,0,0,0},
    {0,1,2,4,6,8,9,10,11,12,13,14,0,0,0,0},
    {0,2,3,4,6,8,9,10,11,12,13,14,0,0,0,0},
    {0,1,2,3,4,6,8,9,10,11,12,13,14,0,0,0},
    {0,2,4,5,6,8,9,10,11,12,13,14,0,0,0,0},
    {0,1,2,4,5,6,8,9,10,11,12,13,14,0,0,0},
    {0,2,3,4,5,6,8,9,10,11,12,13,14,0,0,0},
    {0,1,2,3,4,5,6,8,9,10,11,12,13,14,0,0},
    {0,2,4,6,7,8,9,10,11,12,13,14,0,0,0,0},
    {0,1,2,4,6,7,8,9,10,11,12,13,14,0,0,0},
    {0,2,3,4,6,7,8,9,10,11,12,13,14,0,0,0},
    {0,1,2,3,4,6,7,8,9,10,11,12,13,14,0,0},
    {0,2,4,5,6,7,8,9,10,11,12,13,14,0,0,0},
    {0,1,2,4,5,6,7,8,9,10,11,12,13,14,0,0},
    {0,2,3,4,5,6,7,8,9,10,11,12,13,14,0,0},
    {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,0},
    {0,2,4,6,8,10,12,14,15,0,0,0,0,0,0,0},
    {0,1,2,4,6,8,10,12,14,15,0,0,0,0,0,0},
    {0,2,3,4,6,8,10,12,14,15,0,0,0,0,0,0},
    {0,1,2,3,4,6,8,10,12,14,15,0,0,0,0,0},
    {0,2,4,5,6,8,10,12,14,15,0,0,0,0,0,0},
    {0,1,2,4,5,6,8,10,12,14,15,0,0,0,0,0},
    {0,2,3,4,5,6,8,10,12,14,15,0,0,0,0,0},
    {0,1,2,3,4,5,6,8,10,12,14,15,0,0,0,0},
    {0,2,4,6,7,8,10,12,14,15,0,0,0,0,0,0},
    {0,1,2,4,6,7,8,10,12,14,15,0,0,0,0,0},
    {0,2,3,4,6,7,8,10,12,14,15,0,0,0,0,0},
    {0,1,2,3,4,6,7,8,10,12,14,15,0,0,0,0},
    {0,2,4,5,6,7,8,10,12,14,15,0,0,0,0,0},
    {0,1,2,4,5,6,7,8,10,12,14,15,0,0,0,0},
    {0,2,3,4,5,6,7,8,10,12,14,15,0,0,0,0},
    {0,1,2,3,4,5,6,7,8,10,12,14,15,0,0,0},
    {0,2,4,6,8,9,10,12,14,15,0,0,0,0,0,0},
    {0,1,2,4,6,8,9,10,12,14,15,0,0,0,0,0},
    {0,2,3,4,6,8,9,10,12,14,15,0,0,0,0,0},
    {0,1,2,3,4,6,8,9,10,12,14,15,0,0,0,0},
    {0,2,4,5,6,8,9,10,12,14,15,0,0,0,0,0},
    {0,1,2,4,5,6,8,9,10,12,14,15,0,0,0,0},
    {0,2,3,4,5,6,8,9,10,12,14,15,0,0,0,0},
    {0,1,2,3,4,5,6,8,9,10,12,14,15,0,0,0},
    {0,2,4,6,7,8,9,10,12,14,15,0,0,0,0,0},
    {0,1,2,4,6,7,8,9,10,12,14,15,0,0,0,0},
    {0,2,3,4,6,7,8,9,10,12,14,15,0,0,0,0},
    {0,1,2,3,4,6,7,8,9,10,12,14,15,0,0,0},
    {0,2,4,5,6,7,8,9,10,12,14,15,0,0,0,0},
    {0,1,2,4,5,6,7,8,9,10,12,14,15,0,0,0},
    {0,2,3,4,5,6,7,8,9,10,12,14,15,0,0,0},
    {0,1,2,3,4,5,6,7,8,9,10,12,14,15,0,0},
    {0,2,4,6,8,10,11,12,14,15,0,0,0,0,0,0},
    {0,1,2,4,6,8,10,11,12,14,15,0,0,0,0,0},
    {0,2,3,4,6,8,10,11,12,14,15,0,0,0,0,0},
    {0,1,2,3,4,6,8,10,11,12,14,15,0,0,0,0},
    {0,2,4,5,6,8,10,11,12,14,15,0,0,0,0,0},
    {0,1,2,4,5,6,8,10,11,12,14,15,0,0,0,0},
    {0,2,3,4,5,6,8,10,11,12,14,15,0,0,0,0},
    {0,1,2,3,4,5,6,8,10,11,12,14,15,0,0,0},
    {0,2,4,6,7,8,10,11,12,14,15,0,0,0,0,0},
    {0,1,2,4,6,7,8,10,11,12,14,15,0,0,0,0},
    {0,2,3,4,6,7,8,10,11,12,14,15,0,0,0,0},
    {0,1,2,3,4,6,7,8,10,11,12,14,15,0,0,0},
    {0,2,4,5,6,7,8,10,11,12,14,15,0,0,0,0},
    {0,1,2,4,5,6,7,8,10,11,12,14,15,0,0,0},
    {0,2,3,4,5,6,7,8,10,11,12,14,15,0,0,0},
    {0,1,2,3,4,5,6,7,8,10,11,12,14,15,0,0},
    {0,2,4,6,8,9,10,11,12,14,15,0,0,0,0,0},
    {0,1,2,4,6,8,9,10,11,12,14,15,0,0,0,0},
    {0,2,3,4,6,8,9,10,11,12,14,15,0,0,0,0},
    {0,1,2,3,4,6,8,9,10,11,12,14,15,0,0,0},
    {0,2,4,5,6,8,9,10,11,12,14,15,0,0,0,0},
    {0,1,2,4,5,6,8,9,10,11,12,14,15,0,0,0},
    {0,2,3,4,5,6,8,9,10,11,12,14,15,0,0,0},
    {0,1,2,3,4,5,6,8,9,10,11,12,14,15,0,0},
    {0,2,4,6,7,8,9,10,11,12,14,15,0,0,0,0},
    {0,1,2,4,6,7,8,9,10,11,12,14,15,0,0,0},
    {0,2,3,4,6,7,8,9,10,11,12,14,15,0,0,0},
    {0,1,2,3,4,6,7,8,9,10,11,12,14,15,0,0},
    {0,2,4,5,6,7,8,9,10,11,12,14,15,0,0,0},
    {0,1,2,4,5,6,7,8,9,10,11,12,14,15,0,0},
    {0,2,3,4,5,6,7,8,9,10,11,12,14,15,0,0},
    {0,1,2,3,4,5,6,7,8,9,10,11,12,14,15,0},
    {0,2,4,6,8,10,12,13,14,15,0,0,0,0,0,0},
    {0,1,2,4,6,8,10,12,13,14,15,0,0,0,0,0},
    {0,2,3,4,6,8,10,12,13,14,15,0,0,0,0,0},
    {0,1,2,3,4,6,8,10,12,13,14,15,0,0,0,0},
    {0,2,4,5,6,8,10,12,13,14,15,0,0,0,0,0},
    {0,1,2,4,5,6,8,10,12,13,14,15,0,0,0,0},
    {0,2,3,4,5,6,8,10,12,13,14,15,0,0,0,0},
    {0,1,2,3,4,5,6,8,10,12,13,14,15,0,0,0},
    {0,2,4,6,7,8,10,12,13,14,15,0,0,0,0,0},
    {0,1,2,4,6,7,8,10,12,13,14,15,0,0,0,0},
    {0,2,3,4,6,7,8,10,12,13,14,15,0,0,0,0},
    {0,1,2,3,4,6,7,8,10,12,13,14,15,0,0,0},
    {0,2,4,5,6,7,8,10,12,13,14,15,0,0,0,0},
    {0,1,2,4,5,6,7,8,10,12,13,14,15,0,0,0},
    {0,2,3,4,5,6,7,8,10,12,13,14,15,0,0,0},
    {0,1,2,3,4,5,6,7,8,10,12,13,14,15,0,0},
    {0,2,4,6,8,9,10,12,13,14,15,0,0,0,0,0},
    {0,1,2,4,6,8,9,10,12,13,14,15,0,0,0,0},
    {0,2,3,4,6,8,9,10,12,13,14,15,0,0,0,0},
    {0,1,2,3,4,6,8,9,10,12,13,14,15,0,0,0},
    {0,2,4,5,6,8,9,10,12,13,14,15,0,0,0,0},
    {0,1,2,4,5,6,8,9,10,12,13,14,15,0,0,0},
    {0,2,3,4,5,6,8,9,10,12,13,14,15,0,0,0},
    {0,1,2,3,4,5,6,8,9,10,12,13,14,15,0,0},
    {0,2,4,6,7,8,9,10,12,13,14,15,0,0,0,0},
    {0,1,2,4,6,7,8,9,10,12,13,14,15,0,0,0},
    {0,2,3,4,6,7,8,9,10,12,13,14,15,0,0,0},
    {0,1,2,3,4,6,7,8,9,10,12,13,14,15,0,0},
    {0,2,4,5,6,7,8,9,10,12,13,14,15,0,0,0},
    {0,1,2,4,5,6,7,8,9,10,12,13,14,15,0,0},
    {0,2,3,4,5,6,7,8,9,10,12,13,14,15,0,0},
    {0,1,2,3,4,5,6,7,8,9,10,12,13,14,15,0},
    {0,2,4,6,8,10,11,12,13,14,15,0,0,0,0,0},
    {0,1,2,4,6,8,10,11,12,13,14,15,0,0,0,0},
    {0,2,3,4,6,8,10,11,12,13,14,15,0,0,0,0},
    {0,1,2,3,4,6,8,10,11,12,13,14,15,0,0,0},
    {0,2,4,5,6,8,10,11,12,13,14,15,0,0,0,0},
    {0,1,2,4,5,6,8,10,11,12,13,14,15,0,0,0},
    {0,2,3,4,5,6,8,10,11,12,13,14,15,0,0,0},
    {0,1,2,3,4,5,6,8,10,11,12,13,14,15,0,0},
    {0,2,4,6,7,8,10,11,12,13,14,15,0,0,0,0},
    {0,1,2,4,6,7,8,10,11,12,13,14,15,0,0,0},
    {0,2,3,4,6,7,8,10,11,12,13,14,15,0,0,0},
    {0,1,2,3,4,6,7,8,10,11,12,13,14,15,0,0},
    {0,2,4,5,6,7,8,10,11,12,13,14,15,0,0,0},
    {0,1,2,4,5,6,7,8,10,11,12,13,14,15,0,0},
    {0,2,3,4,5,6,7,8,10,11,12,13,14,15,0,0},
    {0,1,2,3,4,5,6,7,8,10,11,12,13,14,15,0},
    {0,2,4,6,8,9,10,11,12,13,14,15,0,0,0,0},
    {0,1,2,4,6,8,9,10,11,12,13,14,15,0,0,0},
    {0,2,3,4,6,8,9,10,11,12,13,14,15,0,0,0},
    {0,1,2,3,4,6,8,9,10,11,12,13,14,15,0,0},
    {0,2,4,5,6,8,9,10,11,12,13,14,15,0,0,0},
    {0,1,2,4,5,6,8,9,10,11,12,13,14,15,0,0},
    {0,2,3,4,5,6,8,9,10,11,12,13,14,15,0,0},
    {0,1,2,3,4,5,6,8,9,10,11,12,13,14,15,0},
    {0,2,4,6,7,8,9,10,11,12,13,14,15,0,0,0},
    {0,1,2,4,6,7,8,9,10,11,12,13,14,15,0,0},
    {0,2,3,4,6,7,8,9,10,11,12,13,14,15,0,0},
    {0,1,2,3,4,6,7,8,9,10,11,12,13,14,15,0},
    {0,2,4,5,6,7,8,9,10,11,12,13,14,15,0,0},
    {0,1,2,4,5,6,7,8,9,10,11,12,13,14,15,0},
    {0,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0},
    {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15},
};

size_t vbz_compress_bound(size_t n_samples) {
    size_t key_len = (n_samples + 7) / 8;
    size_t payload_max = key_len + 2 * n_samples;
    size_t b0 = ZSTD_compressBound(payload_max);
    size_t b1 = vbz_zstd150_bound(payload_max);
    return b0 > b1 ? b0 : b1;
}

/* ver 0: system libzstd (1.6.0) level 1; ver 1: vendored zstd 1.5.0 level 1. */
static int64_t vbz_compress_into_ver(int ver, const int16_t *samples, size_t n_samples,
                                     uint8_t *out, size_t out_cap, uint8_t *scratch,
                                     size_t scratch_cap) {
    if (n_samples == 0) return 0;
    if (!samples || !out || !scratch) return -1;
    size_t key_len = (n_samples + 7) / 8;
    size_t max_payload = key_len + 2 * n_samples;
    if (scratch_cap < max_payload) return -1;
    memset(scratch, 0, key_len);
    uint8_t *keys = scratch;
    uint8_t *data = scratch + key_len;
    size_t dpos = 0;
    uint16_t prev = 0;
    size_t i = 0;
#if defined(__aarch64__)
    const uint8x8_t weights = {1, 2, 4, 8, 16, 32, 64, 128};
    for (; i + 16 <= n_samples; i += 16) {
        int16x8_t x0 = vld1q_s16(samples + i);
        int16x8_t x1 = vld1q_s16(samples + i + 8);
        int16x8_t xp0 = vextq_s16(vdupq_n_s16((int16_t)prev), x0, 7);
        int16x8_t xp1 = vextq_s16(x0, x1, 7);
        int16x8_t d0 = vsubq_s16(x0, xp0);
        int16x8_t d1 = vsubq_s16(x1, xp1);
        uint16x8_t z0 = vreinterpretq_u16_s16(veorq_s16(vshlq_n_s16(d0, 1), vshrq_n_s16(d0, 15)));
        uint16x8_t z1 = vreinterpretq_u16_s16(veorq_s16(vshlq_n_s16(d1, 1), vshrq_n_s16(d1, 15)));
        uint8x8_t lo0 = vmovn_u16(z0);
        uint8x8_t hi0 = vmovn_u16(vshrq_n_u16(z0, 8));
        uint8x8_t lo1 = vmovn_u16(z1);
        uint8x8_t hi1 = vmovn_u16(vshrq_n_u16(z1, 8));
        uint8x8x2_t zz0 = vzip_u8(lo0, hi0);
        uint8x8x2_t zz1 = vzip_u8(lo1, hi1);
        uint8x16_t b0 = vcombine_u8(zz0.val[0], zz0.val[1]);
        uint8x16_t b1 = vcombine_u8(zz1.val[0], zz1.val[1]);
        uint8x8_t nz0 = vtst_u8(hi0, hi0);
        uint8x8_t nz1 = vtst_u8(hi1, hi1);
        uint8_t k0 = (uint8_t)vaddv_u8(vand_u8(nz0, weights));
        uint8_t k1 = (uint8_t)vaddv_u8(vand_u8(nz1, weights));
        keys[i >> 3] = k0;
        keys[(i >> 3) + 1] = k1;
        uint8x16_t idx0 = vld1q_u8(VBZ_SHUF[k0]);
        uint8x16_t idx1 = vld1q_u8(VBZ_SHUF[k1]);
        vst1q_u8(data + dpos, vqtbl1q_u8(b0, idx0));
        dpos += 8 + (size_t)__builtin_popcount(k0);
        vst1q_u8(data + dpos, vqtbl1q_u8(b1, idx1));
        dpos += 8 + (size_t)__builtin_popcount(k1);
        prev = (uint16_t)vgetq_lane_s16(x1, 7);
    }
    for (; i + 8 <= n_samples; i += 8) {
        int16x8_t x = vld1q_s16(samples + i);
        int16x8_t xp = vextq_s16(vdupq_n_s16((int16_t)prev), x, 7);
        int16x8_t delta = vsubq_s16(x, xp);
        uint16x8_t z = vreinterpretq_u16_s16(veorq_s16(vshlq_n_s16(delta, 1), vshrq_n_s16(delta, 15)));
        uint8x8_t lo = vmovn_u16(z);
        uint8x8_t hi = vmovn_u16(vshrq_n_u16(z, 8));
        uint8x8x2_t zz = vzip_u8(lo, hi);
        uint8x16_t bytes16 = vcombine_u8(zz.val[0], zz.val[1]);
        uint8x8_t nz = vtst_u8(hi, hi);
        uint8_t key = (uint8_t)vaddv_u8(vand_u8(nz, weights));
        keys[i >> 3] = key;
        uint8x16_t idx = vld1q_u8(VBZ_SHUF[key]);
        vst1q_u8(data + dpos, vqtbl1q_u8(bytes16, idx));
        dpos += 8 + (size_t)__builtin_popcount(key);
        prev = (uint16_t)vgetq_lane_s16(x, 7);
    }
#endif
    for (; i < n_samples; i++) {
        uint16_t x = (uint16_t)samples[i];
        uint16_t delta = (uint16_t)(x - prev);
        prev = x;
        uint16_t sign_mask = (uint16_t)(0u - (uint32_t)(delta >> 15));
        uint16_t z = (uint16_t)((uint16_t)(delta << 1) ^ sign_mask);
        if (z < 256) {
            data[dpos++] = (uint8_t)z;
        } else {
            keys[i >> 3] |= (uint8_t)(1u << (i & 7));
            data[dpos++] = (uint8_t)(z & 0xff);
            data[dpos++] = (uint8_t)(z >> 8);
        }
    }
    size_t payload_len = key_len + dpos;
    size_t c;
    if (ver == 1) {
        c = vbz_zstd150_compress(scratch, payload_len, out, out_cap, 1);
        if (vbz_zstd150_is_error(c)) return -1;
    } else {
        static _Thread_local ZSTD_CCtx *g_cctx = NULL;
        if (!g_cctx) g_cctx = ZSTD_createCCtx();
        if (!g_cctx) return -1;
        c = ZSTD_compressCCtx(g_cctx, out, out_cap, scratch, payload_len, 1);
        if (ZSTD_isError(c)) return -1;
    }
    return (int64_t)c;
}

int64_t vbz_compress_into(const int16_t *samples, size_t n_samples, uint8_t *out,
                          size_t out_cap, uint8_t *scratch, size_t scratch_cap) {
    return vbz_compress_into_ver(0, samples, n_samples, out, out_cap, scratch,
                                 scratch_cap);
}

int64_t vbz_compress_legacy_into(const int16_t *samples, size_t n_samples,
                                 uint8_t *out, size_t out_cap, uint8_t *scratch,
                                 size_t scratch_cap) {
    return vbz_compress_into_ver(1, samples, n_samples, out, out_cap, scratch,
                                 scratch_cap);
}

int64_t vbz_compress(const int16_t *samples, size_t n_samples, uint8_t *out,
                     size_t out_cap) {
    if (n_samples == 0) return 0;
    size_t key_len = (n_samples + 7) / 8;
    size_t payload_max = key_len + 2 * n_samples;
    uint8_t *scratch = (uint8_t *)malloc(payload_max);
    if (!scratch) return -1;
    int64_t c = vbz_compress_into(samples, n_samples, out, out_cap, scratch, payload_max);
    free(scratch);
    return c;
}

int64_t vbz_decompress(const uint8_t *comp, size_t comp_len, int16_t *out,
                       size_t out_cap) {
    if (!comp || !out) return -1;
    if (out_cap == 0) return 0;
    size_t key_len = (out_cap + 7) / 8;
    size_t max_payload = key_len + 2 * out_cap;
    uint8_t *scratch = (uint8_t *)malloc(max_payload);
    if (!scratch) return -1;
    size_t d = ZSTD_decompress(scratch, max_payload, comp, comp_len);
    if (ZSTD_isError(d) || d < key_len) {
        free(scratch);
        return -1;
    }
    const uint8_t *keys = scratch;
    const uint8_t *data = scratch + key_len;
    size_t data_len = d - key_len;
    size_t pos = 0;
    uint16_t prev = 0;
    for (size_t i = 0; i < out_cap; i++) {
        uint8_t k = (uint8_t)((keys[i >> 3] >> (i & 7)) & 1);
        uint32_t z;
        if (k == 0) {
            if (pos >= data_len) {
                free(scratch);
                return -1;
            }
            z = data[pos++];
        } else {
            if (pos + 2 > data_len) {
                free(scratch);
                return -1;
            }
            z = (uint32_t)data[pos] | ((uint32_t)data[pos + 1] << 8);
            pos += 2;
        }
        uint16_t delta = (uint16_t)((z >> 1) ^ (0u - (z & 1u)));
        prev = (uint16_t)(prev + delta);
        out[i] = (int16_t)prev;
    }
    free(scratch);
    return (int64_t)out_cap;
}

typedef struct pod5_entry {
    int64_t offset;
    int64_t length;
    int16_t format;
    int16_t content_type;
} pod5_entry;

struct pod5_layout {
    int fd;
    const uint8_t *data;
    size_t size;
    int owns_data;
    pod5_blob_info *blobs;
    uint64_t n_blobs;
    uint64_t blobs_cap;
    uint64_t total_samples;
    uint64_t skeleton_len;
    int16_t *tmp_samples;
    size_t tmp_samples_cap;
    uint8_t *tmp_out;
    size_t tmp_out_cap;
    uint8_t *scratch;
    size_t scratch_cap;
};

static int parse_pod5_footer_entries_ex(const uint8_t *data, size_t size,
                                        uint64_t range_size,
                                        pod5_entry **out_entries, uint32_t *out_n,
                                        char *err, size_t err_cap) {
    if (size < 64) {
        set_err(err, err_cap, "file too small for POD5");
        return 0;
    }
    if (memcmp(data, POD5_MAGIC, 8) != 0 || memcmp(data + size - 8, POD5_MAGIC, 8) != 0) {
        set_err(err, err_cap, "bad POD5 signature");
        return 0;
    }
    const uint8_t *marker = data + 8;
    if (memcmp(data + size - 24, marker, 16) != 0) {
        set_err(err, err_cap, "POD5 section marker mismatch");
        return 0;
    }
    int64_t footer_len = rd_i64(data + size - 32);
    if (footer_len <= 0 || (uint64_t)footer_len > (uint64_t)size - 64) {
        set_err(err, err_cap, "bad POD5 footer length");
        return 0;
    }
    size_t footer_off = size - 32 - (size_t)footer_len;
    if (memcmp(data + footer_off - 8, FOOTER_MAGIC, 8) != 0) {
        set_err(err, err_cap, "bad POD5 footer magic");
        return 0;
    }
    if (memcmp(data + footer_off - 24, marker, 16) != 0) {
        set_err(err, err_cap, "POD5 footer section marker mismatch");
        return 0;
    }
    const uint8_t *fb = data + footer_off;
    size_t fb_len = (size_t)footer_len;
    size_t root = 0;
    if (!fb_root(fb, fb_len, &root)) {
        set_err(err, err_cap, "bad POD5 footer flatbuffer");
        return 0;
    }
    size_t cdata = 0;
    uint32_t cn = 0;
    int cpresent = 0;
    if (!fb_vector_field(fb, fb_len, root, 3, 4, &cdata, &cn, &cpresent) || !cpresent) {
        set_err(err, err_cap, "bad POD5 footer contents");
        return 0;
    }
    if (cn > 1000000u) {
        set_err(err, err_cap, "POD5 footer too many entries");
        return 0;
    }
    pod5_entry *ents = (pod5_entry *)calloc(cn ? cn : 1, sizeof(pod5_entry));
    if (!ents) {
        set_err(err, err_cap, "out of memory");
        return 0;
    }
    for (uint32_t i = 0; i < cn; i++) {
        size_t ep = cdata + (size_t)i * 4;
        if (!fb_ok(fb_len, ep, 4)) {
            set_err(err, err_cap, "bad POD5 footer entry");
            free(ents);
            return 0;
        }
        size_t t = ep + rd_u32(fb + ep);
        if (t >= fb_len) {
            set_err(err, err_cap, "bad POD5 footer entry table");
            free(ents);
            return 0;
        }
        int64_t off = 0, len = 0;
        int16_t fmt = 0, ct = 0;
        if (!fb_i64(fb, fb_len, t, 0, &off, 0) || !fb_i64(fb, fb_len, t, 1, &len, 0) ||
            !fb_i16(fb, fb_len, t, 2, &fmt, 0) || !fb_i16(fb, fb_len, t, 3, &ct, 0)) {
            set_err(err, err_cap, "bad POD5 footer entry fields");
            free(ents);
            return 0;
        }
        if (off < 24 || len <= 0 || (uint64_t)off > range_size ||
            (uint64_t)len > range_size - (uint64_t)off) {
            set_err(err, err_cap, "POD5 embedded file out of range");
            free(ents);
            return 0;
        }
        ents[i].offset = off;
        ents[i].length = len;
        ents[i].format = fmt;
        ents[i].content_type = ct;
    }
    *out_entries = ents;
    *out_n = cn;
    return 1;
}

static int parse_pod5_footer_entries(const uint8_t *data, size_t size,
                                     pod5_entry **out_entries, uint32_t *out_n,
                                     char *err, size_t err_cap) {
    return parse_pod5_footer_entries_ex(data, size, (uint64_t)size, out_entries, out_n,
                                        err, err_cap);
}

static int layout_add_blob(pod5_layout *l, uint64_t orig_offset, uint32_t orig_len,
                           uint32_t samples, uint8_t kind, uint32_t read_idx, char *err,
                           size_t err_cap) {
    if (orig_offset > (uint64_t)l->size ||
        (uint64_t)orig_len > (uint64_t)l->size - orig_offset) {
        set_err(err, err_cap, "POD5 signal blob out of range");
        return 0;
    }
    if (l->n_blobs > 0) {
        const pod5_blob_info *prev = &l->blobs[l->n_blobs - 1];
        uint64_t prev_end = prev->orig_offset + (uint64_t)prev->orig_len;
        if (orig_offset < prev_end) {
            set_err(err, err_cap, "POD5 signal blobs are not in file order");
            return 0;
        }
    }
    if (l->n_blobs == l->blobs_cap) {
        uint64_t ncap = l->blobs_cap ? l->blobs_cap * 2 : 256;
        if (ncap > 100000000ULL) {
            set_err(err, err_cap, "too many POD5 signal rows");
            return 0;
        }
        pod5_blob_info *nb = (pod5_blob_info *)realloc(
            l->blobs, (size_t)ncap * sizeof(pod5_blob_info));
        if (!nb) {
            set_err(err, err_cap, "out of memory");
            return 0;
        }
        l->blobs = nb;
        l->blobs_cap = ncap;
    }
    pod5_blob_info *b = &l->blobs[l->n_blobs++];
    memset(b, 0, sizeof(*b));
    b->orig_offset = orig_offset;
    b->orig_len = orig_len;
    b->samples = samples;
    b->kind = kind;
    b->read_idx = read_idx;
    if (l->total_samples > UINT64_MAX - (uint64_t)samples) {
        set_err(err, err_cap, "POD5 sample count overflow");
        return 0;
    }
    l->total_samples += (uint64_t)samples;
    return 1;
}

static int layout_scan_signal_table(pod5_layout *l, int64_t table_off,
                                    int64_t table_len, char *err, size_t err_cap) {
    if (table_off < 0 || table_len <= 0 || (uint64_t)table_off > (uint64_t)l->size ||
        (uint64_t)table_len > (uint64_t)l->size - (uint64_t)table_off) {
        set_err(err, err_cap, "POD5 signal table out of range");
        return 0;
    }
    arrow_file af;
    if (!arrow_parse(l->data + table_off, (size_t)table_len, &af, err, err_cap)) {
        return 0;
    }
    int col_sig = find_field(&af, "signal");
    int col_samples = find_field(&af, "samples");
    int col_read_id = find_field(&af, "read_id");
    if (col_sig < 0 || col_samples < 0) {
        set_err(err, err_cap, "signal table missing required columns");
        arrow_free(&af);
        return 0;
    }
    const arrow_field *sf = &af.fields[col_sig];
    const arrow_field *smpf = &af.fields[col_samples];
    int is_binary = (sf->type_kind == ARROW_LARGE_BINARY || sf->type_kind == ARROW_BINARY);
    int is_list = (sf->type_kind == ARROW_LARGE_LIST || sf->type_kind == ARROW_LIST);
    if (!is_binary && !is_list) {
        set_err(err, err_cap, "unsupported signal column type %u", sf->type_kind);
        arrow_free(&af);
        return 0;
    }
    if (is_list) {
        if (sf->n_children != 1 || sf->children[0].type_kind != ARROW_INT ||
            sf->children[0].type_bits != 16 || sf->children[0].dict_id >= 0) {
            set_err(err, err_cap, "uncompressed signal list must hold int16");
            arrow_free(&af);
            return 0;
        }
    }
    if (smpf->type_kind != ARROW_INT || smpf->dict_id >= 0) {
        set_err(err, err_cap, "signal samples column must be integer");
        arrow_free(&af);
        return 0;
    }
    const arrow_field *ridf = col_read_id >= 0 ? &af.fields[col_read_id] : NULL;
    int has_rid = ridf && ridf->type_kind == ARROW_FIXED_SIZE_BINARY && ridf->fixed_size == 16;
    uint32_t read_idx = 0;
    uint8_t prev_rid[16];
    int have_prev_rid = 0;
    for (int32_t bi = 0; bi < af.n_batches; bi++) {
        const arrow_batch *b = &af.batches[bi];
        if (is_binary) {
            int64_t off_len = 0, dat_len = 0;
            const uint8_t *off_data = batch_buffer(b, sf->buffer_index + 1, &off_len);
            const uint8_t *dat_data = batch_buffer(b, sf->buffer_index + 2, &dat_len);
            if (!off_data || !dat_data) {
                set_err(err, err_cap, "bad signal blob buffers");
                arrow_free(&af);
                return 0;
            }
            int bits = (sf->type_kind == ARROW_LARGE_BINARY) ? 64 : 32;
            for (int64_t row = 0; row < b->nrows; row++) {
                int64_t v = 0;
                if (!read_uint_col(smpf, b, row, &v) || v < 0 || v > 0xFFFFFFFFLL) {
                    set_err(err, err_cap, "bad signal samples column at row %lld",
                            (long long)row);
                    arrow_free(&af);
                    return 0;
                }
                int64_t o0 = 0, o1 = 0;
                if (!read_int_at(off_data, off_len, row, bits, 1, &o0) ||
                    !read_int_at(off_data, off_len, row + 1, bits, 1, &o1) || o0 < 0 ||
                    o1 < o0 || o1 > dat_len) {
                    set_err(err, err_cap, "bad signal blob offsets");
                    arrow_free(&af);
                    return 0;
                }
                uint64_t blob_len = (uint64_t)(o1 - o0);
                if (blob_len > 0xFFFFFFFFULL) {
                    set_err(err, err_cap, "signal blob too large");
                    arrow_free(&af);
                    return 0;
                }
                const uint8_t *blob = dat_data + o0;
                uint8_t kind = 0;
                if (blob_len >= 4 && blob[0] == 0x28 && blob[1] == 0xb5 &&
                    blob[2] == 0x2f && blob[3] == 0xfd) {
                    kind = 0;
                } else if (blob_len == (uint64_t)v * 2) {
                    kind = 1;
                } else {
                    set_err(err, err_cap,
                            "unsupported signal blob encoding at row %lld",
                            (long long)row);
                    arrow_free(&af);
                    return 0;
                }
                uint64_t orig_offset = (uint64_t)(blob - l->data);
                uint32_t ridx = (uint32_t)l->n_blobs;
                if (has_rid) {
                    const uint8_t *rid = NULL;
                    if (!read_fixed_binary(ridf, b, row, &rid)) {
                        set_err(err, err_cap, "bad signal read_id at row %lld",
                                (long long)row);
                        arrow_free(&af);
                        return 0;
                    }
                    if (have_prev_rid && memcmp(rid, prev_rid, 16) != 0) read_idx++;
                    memcpy(prev_rid, rid, 16);
                    have_prev_rid = 1;
                    ridx = read_idx;
                }
                if (!layout_add_blob(l, orig_offset, (uint32_t)blob_len, (uint32_t)v,
                                     kind, ridx, err, err_cap)) {
                    arrow_free(&af);
                    return 0;
                }
            }
        } else {
            const arrow_field *child = &sf->children[0];
            int64_t off_len = 0, dat_len = 0;
            const uint8_t *off_data = batch_buffer(b, sf->buffer_index + 1, &off_len);
            const uint8_t *dat_data = batch_buffer(b, child->buffer_index + 1, &dat_len);
            if (!off_data || !dat_data) {
                set_err(err, err_cap, "bad uncompressed signal buffers");
                arrow_free(&af);
                return 0;
            }
            int bits = (sf->type_kind == ARROW_LARGE_LIST) ? 64 : 32;
            for (int64_t row = 0; row < b->nrows; row++) {
                int64_t v = 0;
                if (!read_uint_col(smpf, b, row, &v) || v < 0 || v > 0xFFFFFFFFLL) {
                    set_err(err, err_cap, "bad signal samples column at row %lld",
                            (long long)row);
                    arrow_free(&af);
                    return 0;
                }
                int64_t o0 = 0, o1 = 0;
                if (!read_int_at(off_data, off_len, row, bits, 1, &o0) ||
                    !read_int_at(off_data, off_len, row + 1, bits, 1, &o1) || o0 < 0 ||
                    o1 < o0) {
                    set_err(err, err_cap, "bad uncompressed signal offsets");
                    arrow_free(&af);
                    return 0;
                }
                uint64_t count = (uint64_t)(o1 - o0);
                if (count != (uint64_t)v) {
                    set_err(err, err_cap,
                            "uncompressed signal sample count mismatch at row %lld",
                            (long long)row);
                    arrow_free(&af);
                    return 0;
                }
                if (count > 0xFFFFFFFFULL / 2) {
                    set_err(err, err_cap, "signal blob too large");
                    arrow_free(&af);
                    return 0;
                }
                uint64_t byte_off = (uint64_t)o0 * 2;
                uint64_t byte_len = count * 2;
                if (byte_off > (uint64_t)dat_len ||
                    byte_len > (uint64_t)dat_len - byte_off) {
                    set_err(err, err_cap, "bad uncompressed signal data");
                    arrow_free(&af);
                    return 0;
                }
                uint64_t orig_offset = (uint64_t)(dat_data - l->data) + byte_off;
                uint32_t ridx = (uint32_t)l->n_blobs;
                if (has_rid) {
                    const uint8_t *rid = NULL;
                    if (!read_fixed_binary(ridf, b, row, &rid)) {
                        set_err(err, err_cap, "bad signal read_id at row %lld",
                                (long long)row);
                        arrow_free(&af);
                        return 0;
                    }
                    if (have_prev_rid && memcmp(rid, prev_rid, 16) != 0) read_idx++;
                    memcpy(prev_rid, rid, 16);
                    have_prev_rid = 1;
                    ridx = read_idx;
                }
                if (!layout_add_blob(l, orig_offset, (uint32_t)byte_len, (uint32_t)v, 1,
                                     ridx, err, err_cap)) {
                    arrow_free(&af);
                    return 0;
                }
            }
        }
    }
    arrow_free(&af);
    return 1;
}

static int layout_init(pod5_layout *l, char *err, size_t err_cap) {
    pod5_entry *entries = NULL;
    uint32_t n_entries = 0;
    if (!parse_pod5_footer_entries(l->data, l->size, &entries, &n_entries, err,
                                   err_cap)) {
        return 0;
    }
    for (uint32_t i = 1; i < n_entries; i++) {
        pod5_entry key = entries[i];
        int32_t j = (int32_t)i - 1;
        while (j >= 0 && entries[j].offset > key.offset) {
            entries[j + 1] = entries[j];
            j--;
        }
        entries[j + 1] = key;
    }
    int found_signal = 0;
    for (uint32_t i = 0; i < n_entries; i++) {
        if (entries[i].content_type == POD5_CONTENT_SIGNAL) {
            found_signal = 1;
            if (!layout_scan_signal_table(l, entries[i].offset, entries[i].length, err,
                                          err_cap)) {
                free(entries);
                return 0;
            }
        }
    }
    free(entries);
    if (!found_signal) {
        set_err(err, err_cap, "POD5 missing signal table");
        return 0;
    }
    uint64_t blob_total = 0;
    uint64_t max_samples = 0;
    for (uint64_t i = 0; i < l->n_blobs; i++) {
        blob_total += (uint64_t)l->blobs[i].orig_len;
        if ((uint64_t)l->blobs[i].samples > max_samples) {
            max_samples = (uint64_t)l->blobs[i].samples;
        }
    }
    if (blob_total > (uint64_t)l->size) {
        set_err(err, err_cap, "POD5 blob total exceeds file size");
        return 0;
    }
    l->skeleton_len = (uint64_t)l->size - blob_total;
    size_t key_len = ((size_t)max_samples + 7) / 8;
    size_t scratch_cap = key_len + 2 * (size_t)max_samples;
    if (scratch_cap == 0) scratch_cap = 1;
    l->scratch = (uint8_t *)malloc(scratch_cap);
    l->tmp_samples_cap = (size_t)(max_samples ? max_samples : 1);
    l->tmp_samples = (int16_t *)malloc(l->tmp_samples_cap * sizeof(int16_t));
    l->tmp_out_cap = vbz_compress_bound((size_t)max_samples);
    if (l->tmp_out_cap == 0) l->tmp_out_cap = 1;
    l->tmp_out = (uint8_t *)malloc(l->tmp_out_cap);
    if (!l->scratch || !l->tmp_samples || !l->tmp_out) {
        set_err(err, err_cap, "out of memory");
        return 0;
    }
    l->scratch_cap = scratch_cap;
    for (uint64_t i = 0; i < l->n_blobs; i++) {
        pod5_blob_info *b = &l->blobs[i];
        if (b->kind != 0 || b->samples == 0) continue;
        const uint8_t *blob = l->data + b->orig_offset;
        char sub[256] = {0};
        if (!vbz_decode_into(blob, b->orig_len, l->tmp_samples, b->samples, l->scratch,
                             l->scratch_cap, sub, sizeof(sub))) {
            set_err(err, err_cap, "VBZ decode failed at signal row %llu: %s",
                    (unsigned long long)i, sub);
            return 0;
        }
        int64_t c = vbz_compress_into(l->tmp_samples, b->samples, l->tmp_out,
                                      l->tmp_out_cap, l->scratch, l->scratch_cap);
        if (c < 0) {
            set_err(err, err_cap, "VBZ recompress failed at signal row %llu",
                    (unsigned long long)i);
            return 0;
        }
        if ((uint64_t)c == (uint64_t)b->orig_len &&
            memcmp(l->tmp_out, blob, b->orig_len) == 0) {
            b->reserved = 0;
            continue;
        }
        c = vbz_compress_legacy_into(l->tmp_samples, b->samples, l->tmp_out,
                                     l->tmp_out_cap, l->scratch, l->scratch_cap);
        if (c < 0) {
            set_err(err, err_cap, "legacy VBZ recompress failed at signal row %llu",
                    (unsigned long long)i);
            return 0;
        }
        if ((uint64_t)c == (uint64_t)b->orig_len &&
            memcmp(l->tmp_out, blob, b->orig_len) == 0) {
            b->reserved = 1;
        } else {
            b->fallback = 1;
            b->reserved = 0;
        }
    }
    return 1;
}

pod5_layout *pod5_layout_open_path(const char *path, char *err, size_t err_cap) {
    pod5_layout *l = (pod5_layout *)calloc(1, sizeof(pod5_layout));
    if (!l) {
        set_err(err, err_cap, "out of memory");
        return NULL;
    }
    l->fd = -1;
    if (!map_file(path, &l->fd, &l->data, &l->size, err, err_cap)) {
        free(l);
        return NULL;
    }
    l->owns_data = 2;
    if (!layout_init(l, err, err_cap)) {
        pod5_layout_close(l);
        return NULL;
    }
    return l;
}

pod5_layout *pod5_layout_open_mem(const uint8_t *data, size_t len, char *err,
                                  size_t err_cap) {
    if (!data || len == 0) {
        set_err(err, err_cap, "empty POD5 input");
        return NULL;
    }
    pod5_layout *l = (pod5_layout *)calloc(1, sizeof(pod5_layout));
    if (!l) {
        set_err(err, err_cap, "out of memory");
        return NULL;
    }
    l->fd = -1;
    l->data = data;
    l->size = len;
    l->owns_data = 0;
    if (!layout_init(l, err, err_cap)) {
        pod5_layout_close(l);
        return NULL;
    }
    return l;
}

void pod5_layout_close(pod5_layout *l) {
    if (!l) return;
    free(l->blobs);
    free(l->tmp_samples);
    free(l->tmp_out);
    free(l->scratch);
    if (l->owns_data == 2 && l->data && l->size) munmap((void *)l->data, l->size);
    if (l->owns_data == 1) free((void *)l->data);
    if (l->fd >= 0) close(l->fd);
    free(l);
}

uint64_t pod5_layout_file_size(const pod5_layout *l) {
    return l ? (uint64_t)l->size : 0;
}

uint64_t pod5_layout_skeleton_len(const pod5_layout *l) {
    return l ? l->skeleton_len : 0;
}

uint64_t pod5_layout_num_blobs(const pod5_layout *l) {
    return l ? l->n_blobs : 0;
}

uint64_t pod5_layout_total_samples(const pod5_layout *l) {
    return l ? l->total_samples : 0;
}

int pod5_layout_skeleton(const pod5_layout *l, uint8_t *out, size_t out_cap,
                         char *err, size_t err_cap) {
    if (!l || !out) {
        set_err(err, err_cap, "null argument");
        return -1;
    }
    if ((uint64_t)out_cap < l->skeleton_len) {
        set_err(err, err_cap, "skeleton buffer too small");
        return -1;
    }
    size_t pos = 0, out_pos = 0;
    for (uint64_t i = 0; i < l->n_blobs; i++) {
        uint64_t start = l->blobs[i].orig_offset;
        uint64_t end = start + (uint64_t)l->blobs[i].orig_len;
        if (start > (uint64_t)l->size || end > (uint64_t)l->size ||
            start < (uint64_t)pos) {
            set_err(err, err_cap, "bad blob layout");
            return -1;
        }
        if (start > (uint64_t)pos) {
            memcpy(out + out_pos, l->data + pos, (size_t)(start - (uint64_t)pos));
            out_pos += (size_t)(start - (uint64_t)pos);
        }
        pos = (size_t)end;
    }
    if (pos < l->size) {
        memcpy(out + out_pos, l->data + pos, l->size - pos);
        out_pos += l->size - pos;
    }
    if ((uint64_t)out_pos != l->skeleton_len) {
        set_err(err, err_cap, "skeleton length mismatch");
        return -1;
    }
    return 0;
}

int pod5_layout_blob_info(const pod5_layout *l, uint64_t index,
                          pod5_blob_info *out, char *err, size_t err_cap) {
    if (!l || !out) {
        set_err(err, err_cap, "null argument");
        return -1;
    }
    if (index >= l->n_blobs) {
        set_err(err, err_cap, "blob index out of range");
        return -1;
    }
    *out = l->blobs[index];
    return 0;
}

int64_t pod5_layout_blob_bytes(const pod5_layout *l, uint64_t index, uint8_t *out,
                               size_t out_cap, char *err, size_t err_cap) {
    if (!l || !out) {
        set_err(err, err_cap, "null argument");
        return -1;
    }
    if (index >= l->n_blobs) {
        set_err(err, err_cap, "blob index out of range");
        return -1;
    }
    const pod5_blob_info *b = &l->blobs[index];
    if ((uint64_t)out_cap < (uint64_t)b->orig_len) {
        set_err(err, err_cap, "blob buffer too small");
        return -1;
    }
    if (b->orig_len > 0) memcpy(out, l->data + b->orig_offset, b->orig_len);
    return (int64_t)b->orig_len;
}

static void store_i16_le(uint8_t *out, const int16_t *src, size_t n) {
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    for (size_t i = 0; i < n; i++) {
        uint16_t u = (uint16_t)src[i];
        out[2 * i] = (uint8_t)(u & 0xff);
        out[2 * i + 1] = (uint8_t)(u >> 8);
    }
#else
    if (n > 0) memcpy(out, src, n * 2);
#endif
}

int64_t pod5_layout_blob_samples_bytes(const pod5_layout *l, uint64_t index,
                                       uint8_t *out, size_t out_cap, char *err,
                                       size_t err_cap) {
    if (!l || !out) {
        set_err(err, err_cap, "null argument");
        return -1;
    }
    if (index >= l->n_blobs) {
        set_err(err, err_cap, "blob index out of range");
        return -1;
    }
    const pod5_blob_info *b = &l->blobs[index];
    uint64_t need = (uint64_t)b->samples * 2;
    if ((uint64_t)out_cap < need) {
        set_err(err, err_cap, "samples buffer too small");
        return -1;
    }
    if (b->samples == 0) return 0;
    if (b->kind == 1) {
        memcpy(out, l->data + b->orig_offset, (size_t)need);
        return (int64_t)need;
    }
    char sub[256] = {0};
    if (!vbz_decode_into(l->data + b->orig_offset, b->orig_len, l->tmp_samples,
                         b->samples, l->scratch, l->scratch_cap, sub, sizeof(sub))) {
        set_err(err, err_cap, "VBZ decode failed: %s", sub);
        return -1;
    }
    store_i16_le(out, l->tmp_samples, b->samples);
    return (int64_t)need;
}

static int64_t vbz_compress_le_into_ver(int ver, const uint8_t *samples_le,
                                        size_t samples_bytes, uint8_t *out,
                                        size_t out_cap, uint8_t *scratch,
                                        size_t scratch_cap) {
    if ((samples_bytes & 1) != 0) return -1;
    size_t n_samples = samples_bytes / 2;
    if (n_samples == 0) return 0;
    if (!samples_le || !out || !scratch) return -1;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    int16_t *tmp = (int16_t *)malloc(n_samples * sizeof(int16_t));
    if (!tmp) return -1;
    for (size_t i = 0; i < n_samples; i++) {
        uint16_t u = (uint16_t)samples_le[2 * i] |
                     ((uint16_t)samples_le[2 * i + 1] << 8);
        tmp[i] = (int16_t)u;
    }
    int64_t r = vbz_compress_into_ver(ver, tmp, n_samples, out, out_cap, scratch,
                                      scratch_cap);
    free(tmp);
    return r;
#else
    if (((uintptr_t)samples_le & 1) == 0) {
        return vbz_compress_into_ver(ver, (const int16_t *)samples_le, n_samples, out,
                                     out_cap, scratch, scratch_cap);
    }
    int16_t *tmp = (int16_t *)malloc(n_samples * sizeof(int16_t));
    if (!tmp) return -1;
    memcpy(tmp, samples_le, samples_bytes);
    int64_t r = vbz_compress_into_ver(ver, tmp, n_samples, out, out_cap, scratch,
                                      scratch_cap);
    free(tmp);
    return r;
#endif
}

int64_t vbz_compress_le_into(const uint8_t *samples_le, size_t samples_bytes,
                             uint8_t *out, size_t out_cap, uint8_t *scratch,
                             size_t scratch_cap) {
    return vbz_compress_le_into_ver(0, samples_le, samples_bytes, out, out_cap, scratch,
                                    scratch_cap);
}

int64_t vbz_compress_legacy_le_into(const uint8_t *samples_le, size_t samples_bytes,
                                    uint8_t *out, size_t out_cap, uint8_t *scratch,
                                    size_t scratch_cap) {
    return vbz_compress_le_into_ver(1, samples_le, samples_bytes, out, out_cap, scratch,
                                    scratch_cap);
}

/* Extract the 16-byte read_id for each signal blob row from a P5MD metadata
 * payload (skeleton + blob table). Writes n_blobs * 16 bytes to out_ids. */
int64_t pod5_metadata_read_ids(const uint8_t *md, size_t md_len,
                               uint8_t *out_ids, size_t out_cap,
                               char *err, size_t err_cap) {
    if (!md || md_len < 32) {
        set_err(err, err_cap, "P5MD too small");
        return -1;
    }
    if (memcmp(md, "P5MD", 4) != 0) {
        set_err(err, err_cap, "bad P5MD magic");
        return -1;
    }
    if (md[4] != 1) {
        set_err(err, err_cap, "bad P5MD version");
        return -1;
    }
    uint64_t skeleton_len = rd_u64(md + 8);
    uint64_t n_blobs = rd_u64(md + 16);
    if (skeleton_len > (uint64_t)md_len - 32) {
        set_err(err, err_cap, "P5MD skeleton length");
        return -1;
    }
    size_t table_off = 32 + (size_t)skeleton_len;
    if (n_blobs > ((uint64_t)md_len - (uint64_t)table_off) / 20) {
        set_err(err, err_cap, "P5MD blob table overflow");
        return -1;
    }
    if ((uint64_t)table_off + n_blobs * 20 != (uint64_t)md_len) {
        set_err(err, err_cap, "P5MD length mismatch");
        return -1;
    }
    const uint8_t *skel = md + 32;
    uint64_t orig_size = skeleton_len;
    for (uint64_t i = 0; i < n_blobs; i++) {
        size_t e = table_off + (size_t)i * 20;
        uint64_t bo = rd_u64(md + e);
        uint32_t bl = rd_u32(md + e + 8);
        if (bo > UINT64_MAX - bl) {
            set_err(err, err_cap, "P5MD blob offset overflow");
            return -1;
        }
        orig_size += (uint64_t)bl;
    }
    pod5_entry *entries = NULL;
    uint32_t n_entries = 0;
    if (!parse_pod5_footer_entries_ex(skel, (size_t)skeleton_len, orig_size,
                                      &entries, &n_entries, err, err_cap)) {
        return -1;
    }
    int64_t reads_off = -1;
    int64_t reads_len = 0;
    for (uint32_t i = 0; i < n_entries; i++) {
        if (entries[i].content_type == POD5_CONTENT_READS) {
            reads_off = entries[i].offset;
            reads_len = entries[i].length;
            break;
        }
    }
    free(entries);
    if (reads_off < 0 || reads_len <= 0) {
        set_err(err, err_cap, "POD5 reads table missing");
        return -1;
    }
    uint64_t r_start = (uint64_t)reads_off;
    uint64_t r_end = r_start + (uint64_t)reads_len;
    uint64_t removed = 0;
    for (uint64_t i = 0; i < n_blobs; i++) {
        size_t e = table_off + (size_t)i * 20;
        uint64_t bo = rd_u64(md + e);
        uint32_t bl = rd_u32(md + e + 8);
        uint64_t bend = bo + (uint64_t)bl;
        if (bo < r_end && bend > r_start) {
            set_err(err, err_cap, "POD5 reads table overlaps blob");
            return -1;
        }
        if (bend <= r_start) removed += (uint64_t)bl;
    }
    if (r_start < removed) {
        set_err(err, err_cap, "POD5 reads table offset underflow");
        return -1;
    }
    uint64_t sk_off = r_start - removed;
    if (sk_off > skeleton_len || (uint64_t)reads_len > skeleton_len - sk_off) {
        set_err(err, err_cap, "POD5 reads table out of skeleton");
        return -1;
    }
    arrow_file af;
    if (!arrow_parse(skel + sk_off, (size_t)reads_len, &af, err, err_cap)) {
        return -1;
    }
    int col = find_field(&af, "read_id");
    if (col < 0) {
        arrow_free(&af);
        set_err(err, err_cap, "POD5 reads table missing read_id");
        return -1;
    }
    const arrow_field *fld = &af.fields[col];
    if (fld->type_kind != ARROW_FIXED_SIZE_BINARY || fld->fixed_size != 16) {
        arrow_free(&af);
        set_err(err, err_cap, "POD5 reads read_id type");
        return -1;
    }
    uint64_t row_out = 0;
    for (int32_t bi = 0; bi < af.n_batches; bi++) {
        const arrow_batch *b = &af.batches[bi];
        for (int64_t row = 0; row < b->nrows; row++) {
            const uint8_t *rid = NULL;
            if (!read_fixed_binary(fld, b, row, &rid)) {
                arrow_free(&af);
                set_err(err, err_cap, "POD5 bad read_id row");
                return -1;
            }
            if ((row_out + 1) * 16 > (uint64_t)out_cap) {
                arrow_free(&af);
                set_err(err, err_cap, "POD5 read id output too small");
                return -1;
            }
            memcpy(out_ids + row_out * 16, rid, 16);
            row_out++;
        }
    }
    arrow_free(&af);
    return (int64_t)row_out;
}
