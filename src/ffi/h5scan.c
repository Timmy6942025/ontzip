#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include "h5scan.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define H5SCAN_MAX_PATH 1024
#define H5SCAN_MAX_LAYOUT_DIMS (H5SCAN_MAX_RANK + 1)
#define H5SCAN_MAX_OH_CHUNKS 4096
#define H5SCAN_MAX_OH_MSGS 65536
#define H5SCAN_MAX_BT_DEPTH 64
#define H5SCAN_MAX_META_BYTES (64u * 1024u * 1024u)

static void set_err(char *err, size_t cap, const char *fmt, ...) {
    if (!err || cap == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, cap, fmt, ap);
    va_end(ap);
}

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p) {
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static uint64_t rd_var(const uint8_t *p, unsigned n) {
    uint64_t v = 0;
    for (unsigned i = 0; i < n && i < 8; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}

static unsigned floor_log2_u64(uint64_t n) {
    unsigned r = 0;
    if (n == 0) return 0;
    while (n >>= 1) r++;
    return r;
}

static unsigned limit_enc_size(uint64_t limit) {
    return (floor_log2_u64(limit) / 8) + 1;
}

static int bit_get_msb(const uint8_t *buf, uint64_t bit) {
    return (buf[bit / 8] >> (7 - (bit % 8))) & 1;
}

static int mul_overflow_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a != 0 && b > UINT64_MAX / a) return 1;
    *out = a * b;
    return 0;
}

typedef struct raw_msg {
    uint16_t type;
    uint8_t flags;
    uint32_t size;
    const uint8_t *data;
} raw_msg;

typedef struct oh_ctx {
    raw_msg *msgs;
    size_t nmsgs, msgs_cap;
    uint8_t **bufs;
    size_t nbufs, bufs_cap;
    uint64_t *cont_off;
    uint64_t *cont_len;
    size_t ncont, cont_cap, cont_head;
    int version;
    int crt_order;
} oh_ctx;

typedef struct ds_rec {
    h5scan_dataset ds;
    char *path;
    uint32_t filter_offset;
} ds_rec;

struct h5scan {
    int fd;
    uint64_t file_size;
    uint64_t base;
    uint64_t eof;
    uint8_t off_size;
    uint8_t len_size;
    uint8_t sb_version;
    uint16_t leaf_k;
    uint16_t internal_k;
    uint64_t root_addr;
    ds_rec *datasets;
    uint64_t ndatasets, datasets_cap;
    h5scan_chunk *chunks;
    uint64_t nchunks, chunks_cap;
    h5scan_filter *filters;
    uint64_t nfilters, filters_cap;
    uint64_t *visited;
    size_t nvisited, visited_cap;
};

typedef struct obj_meta {
    int has_dataspace;
    uint8_t ds_version;
    uint8_t ds_type;
    uint32_t rank;
    uint64_t dims[H5SCAN_MAX_RANK];
    uint64_t max_dims[H5SCAN_MAX_RANK];
    uint64_t npoints;

    int has_datatype;
    uint8_t dt_class;
    uint8_t dt_version;
    uint32_t dt_size;
    uint32_t dt_bitfield;

    int has_layout;
    uint8_t layout_version;
    uint8_t layout_class;
    uint8_t layout_flags;
    uint32_t layout_ndims;
    uint64_t layout_dims[H5SCAN_MAX_LAYOUT_DIMS];
    uint64_t chunk_dims[H5SCAN_MAX_RANK];
    uint32_t chunk_rank;
    uint64_t elem_size;
    uint64_t raw_chunk_size;
    uint64_t idx_addr;
    uint32_t idx_type;
    uint64_t contig_addr;
    uint64_t contig_size;
    uint64_t compact_size;
    uint64_t single_nbytes;
    uint32_t single_filter_mask;
    uint8_t farray_page_bits;
    uint8_t earray_params[5];
    uint32_t bt2_node_size;
    uint8_t bt2_split;
    uint8_t bt2_merge;

    int has_filter;
    uint8_t filter_version;
    uint32_t nfilters;
    h5scan_filter filters[H5SCAN_MAX_FILTERS];

    int has_symtab;
    uint64_t symtab_btree;
    uint64_t symtab_heap;

    int has_link_info;
    uint8_t li_flags;
    uint64_t li_heap;
    uint64_t li_name_btree;
    uint64_t li_corder_btree;

    int has_group_info;
    int has_link_msg;
} obj_meta;

typedef struct chunk_vec {
    h5scan_chunk *items;
    uint64_t n, cap;
} chunk_vec;

typedef struct link_ent {
    char *name;
    uint64_t target;
} link_ent;

typedef struct link_vec {
    link_ent *items;
    size_t n, cap;
} link_vec;

static int link_vec_push(link_vec *lv, const char *name, uint64_t target, char *err,
                         size_t err_cap) {
    if (lv->n == lv->cap) {
        size_t ncap = lv->cap ? lv->cap * 2 : 16;
        link_ent *p = (link_ent *)realloc(lv->items, ncap * sizeof(*p));
        if (!p) {
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        lv->items = p;
        lv->cap = ncap;
    }
    char *copy = (char *)malloc(strlen(name) + 1);
    if (!copy) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    strcpy(copy, name);
    lv->items[lv->n].name = copy;
    lv->items[lv->n].target = target;
    lv->n++;
    return 0;
}

static void link_vec_free(link_vec *lv) {
    for (size_t i = 0; i < lv->n; i++) free(lv->items[i].name);
    free(lv->items);
    memset(lv, 0, sizeof(*lv));
}

static int cmp_link_ent(const void *a, const void *b) {
    const link_ent *x = (const link_ent *)a;
    const link_ent *y = (const link_ent *)b;
    return strcmp(x->name, y->name);
}

static int read_at(h5scan *s, uint64_t off, void *buf, size_t n) {
    if (off > s->file_size || (uint64_t)n > s->file_size - off) return -1;
    uint8_t *p = (uint8_t *)buf;
    size_t done = 0;
    while (done < n) {
        ssize_t r = pread(s->fd, p + done, n - done, (off_t)(off + done));
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return -1;
        done += (size_t)r;
    }
    return 0;
}

static int dec_addr(h5scan *s, const uint8_t **pp, const uint8_t *end, uint64_t *out) {
    if ((size_t)(end - *pp) < s->off_size) return -1;
    const uint8_t *p = *pp;
    int all_ff = 1;
    uint64_t v = 0;
    for (unsigned i = 0; i < s->off_size; i++) {
        if (p[i] != 0xff) all_ff = 0;
        if (i < 8) v |= (uint64_t)p[i] << (8 * i);
    }
    *out = all_ff ? H5SCAN_UNDEF : v;
    *pp += s->off_size;
    return 0;
}

static int dec_len(h5scan *s, const uint8_t **pp, const uint8_t *end, uint64_t *out) {
    if ((size_t)(end - *pp) < s->len_size) return -1;
    const uint8_t *p = *pp;
    int all_ff = 1;
    uint64_t v = 0;
    for (unsigned i = 0; i < s->len_size; i++) {
        if (p[i] != 0xff) all_ff = 0;
        if (i < 8) v |= (uint64_t)p[i] << (8 * i);
    }
    *out = all_ff ? H5SCAN_UNDEF : v;
    *pp += s->len_size;
    return 0;
}

static void oh_ctx_free(oh_ctx *c) {
    if (!c) return;
    for (size_t i = 0; i < c->nbufs; i++) free(c->bufs[i]);
    free(c->bufs);
    free(c->msgs);
    free(c->cont_off);
    free(c->cont_len);
    memset(c, 0, sizeof(*c));
}

static int oh_add_buf(oh_ctx *c, uint8_t *buf) {
    if (c->nbufs == c->bufs_cap) {
        size_t ncap = c->bufs_cap ? c->bufs_cap * 2 : 8;
        uint8_t **p = (uint8_t **)realloc(c->bufs, ncap * sizeof(*p));
        if (!p) return -1;
        c->bufs = p;
        c->bufs_cap = ncap;
    }
    c->bufs[c->nbufs++] = buf;
    return 0;
}

static int oh_add_msg(oh_ctx *c, uint16_t type, uint8_t flags, const uint8_t *data,
                      uint32_t size) {
    if (c->nmsgs >= H5SCAN_MAX_OH_MSGS) return -1;
    if (c->nmsgs == c->msgs_cap) {
        size_t ncap = c->msgs_cap ? c->msgs_cap * 2 : 16;
        raw_msg *p = (raw_msg *)realloc(c->msgs, ncap * sizeof(*p));
        if (!p) return -1;
        c->msgs = p;
        c->msgs_cap = ncap;
    }
    c->msgs[c->nmsgs].type = type;
    c->msgs[c->nmsgs].flags = flags;
    c->msgs[c->nmsgs].size = size;
    c->msgs[c->nmsgs].data = data;
    c->nmsgs++;
    return 0;
}

static int oh_add_cont(oh_ctx *c, uint64_t off, uint64_t len) {
    if (c->ncont >= H5SCAN_MAX_OH_CHUNKS) return -1;
    if (c->ncont == c->cont_cap) {
        size_t ncap = c->cont_cap ? c->cont_cap * 2 : 4;
        uint64_t *po = (uint64_t *)realloc(c->cont_off, ncap * sizeof(*po));
        if (!po) return -1;
        c->cont_off = po;
        uint64_t *pl = (uint64_t *)realloc(c->cont_len, ncap * sizeof(*pl));
        if (!pl) return -1;
        c->cont_len = pl;
        c->cont_cap = ncap;
    }
    c->cont_off[c->ncont] = off;
    c->cont_len[c->ncont] = len;
    c->ncont++;
    return 0;
}

static int parse_oh_chunk_v1(h5scan *s, oh_ctx *c, const uint8_t *buf, size_t len,
                             char *err, size_t err_cap) {
    size_t pos = 0;
    while (pos + 8 <= len) {
        uint16_t type = rd16(buf + pos);
        uint16_t msize = rd16(buf + pos + 2);
        uint8_t flags = buf[pos + 4];
        if (pos + 8 + (size_t)msize > len) {
            set_err(err, err_cap, "object header v1 message overruns chunk");
            return -1;
        }
        const uint8_t *data = buf + pos + 8;
        if (type == 0x10) {
            const uint8_t *p = data;
            const uint8_t *end = data + msize;
            uint64_t coff = 0, clen = 0;
            if (dec_addr(s, &p, end, &coff) != 0 || dec_len(s, &p, end, &clen) != 0) {
                set_err(err, err_cap, "bad object header continuation message");
                return -1;
            }
            if (oh_add_cont(c, coff, clen) != 0) {
                set_err(err, err_cap, "too many object header continuations");
                return -1;
            }
        } else if (type != 0) {
            if (oh_add_msg(c, type, flags, data, msize) != 0) {
                set_err(err, err_cap, "too many object header messages");
                return -1;
            }
        }
        pos += 8 + (size_t)msize;
    }
    return 0;
}

static int parse_oh_chunk_v2(h5scan *s, oh_ctx *c, const uint8_t *buf, size_t len,
                             char *err, size_t err_cap) {
    (void)s;
    size_t pos = 0;
    while (pos + 4 <= len) {
        uint8_t type = buf[pos];
        uint16_t msize = rd16(buf + pos + 1);
        uint8_t flags = buf[pos + 3];
        pos += 4;
        if (c->crt_order) {
            if (pos + 2 > len) break;
            pos += 2;
        }
        if (pos + (size_t)msize > len) {
            set_err(err, err_cap, "object header v2 message overruns chunk");
            return -1;
        }
        const uint8_t *data = buf + pos;
        if (type == 0x10) {
            const uint8_t *p = data;
            const uint8_t *end = data + msize;
            uint64_t coff = 0, clen = 0;
            if (dec_addr(s, &p, end, &coff) != 0 || dec_len(s, &p, end, &clen) != 0) {
                set_err(err, err_cap, "bad object header continuation message");
                return -1;
            }
            if (oh_add_cont(c, coff, clen) != 0) {
                set_err(err, err_cap, "too many object header continuations");
                return -1;
            }
        } else if (type != 0) {
            if (oh_add_msg(c, type, flags, data, msize) != 0) {
                set_err(err, err_cap, "too many object header messages");
                return -1;
            }
        }
        pos += (size_t)msize;
    }
    return 0;
}

static int parse_object_header(h5scan *s, uint64_t addr, oh_ctx *c, char *err,
                               size_t err_cap) {
    memset(c, 0, sizeof(*c));
    if (addr == H5SCAN_UNDEF) {
        set_err(err, err_cap, "undefined object header address");
        return -1;
    }
    uint64_t abs = s->base + addr;
    uint8_t hdr[16];
    if (read_at(s, abs, hdr, sizeof(hdr)) != 0) {
        set_err(err, err_cap, "cannot read object header at %llu",
                (unsigned long long)abs);
        return -1;
    }
    if (memcmp(hdr, "OHDR", 4) == 0) {
        if (hdr[4] != 2) {
            set_err(err, err_cap, "unsupported object header version %u", hdr[4]);
            return -1;
        }
        uint8_t flags = hdr[5];
        size_t prefix = 6;
        if (flags & 0x20) prefix += 16;
        if (flags & 0x10) prefix += 4;
        unsigned szw = 1u << (flags & 3u);
        prefix += szw;
        if (prefix > 64) {
            set_err(err, err_cap, "bad object header v2 prefix");
            return -1;
        }
        uint8_t pbuf[64];
        if (read_at(s, abs, pbuf, prefix) != 0) {
            set_err(err, err_cap, "cannot read object header v2 prefix");
            return -1;
        }
        size_t szoff = 6 + ((flags & 0x20) ? 16 : 0) + ((flags & 0x10) ? 4 : 0);
        uint64_t chunk0 = rd_var(pbuf + szoff, szw);
        if (chunk0 > H5SCAN_MAX_META_BYTES) {
            set_err(err, err_cap, "object header chunk too large");
            return -1;
        }
        c->version = 2;
        c->crt_order = (flags & 0x04) != 0;
        uint8_t *buf = (uint8_t *)malloc((size_t)chunk0 + 1);
        if (!buf) {
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        if (chunk0 > 0 && read_at(s, abs + prefix, buf, (size_t)chunk0) != 0) {
            free(buf);
            set_err(err, err_cap, "cannot read object header v2 chunk 0");
            return -1;
        }
        if (oh_add_buf(c, buf) != 0) {
            free(buf);
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        if (parse_oh_chunk_v2(s, c, buf, (size_t)chunk0, err, err_cap) != 0) {
            oh_ctx_free(c);
            return -1;
        }
        while (c->cont_head < c->ncont) {
            uint64_t coff = c->cont_off[c->cont_head];
            uint64_t clen = c->cont_len[c->cont_head];
            c->cont_head++;
            if (clen < 8 || clen > H5SCAN_MAX_META_BYTES) {
                set_err(err, err_cap, "bad object header continuation length");
                oh_ctx_free(c);
                return -1;
            }
            uint8_t *cbuf = (uint8_t *)malloc((size_t)clen);
            if (!cbuf) {
                set_err(err, err_cap, "out of memory");
                oh_ctx_free(c);
                return -1;
            }
            if (read_at(s, s->base + coff, cbuf, (size_t)clen) != 0) {
                free(cbuf);
                set_err(err, err_cap, "cannot read object header continuation");
                oh_ctx_free(c);
                return -1;
            }
            if (memcmp(cbuf, "OCHK", 4) != 0) {
                free(cbuf);
                set_err(err, err_cap, "bad object header continuation signature");
                oh_ctx_free(c);
                return -1;
            }
            if (oh_add_buf(c, cbuf) != 0) {
                free(cbuf);
                set_err(err, err_cap, "out of memory");
                oh_ctx_free(c);
                return -1;
            }
            if (parse_oh_chunk_v2(s, c, cbuf + 4, (size_t)clen - 8, err, err_cap) != 0) {
                oh_ctx_free(c);
                return -1;
            }
        }
        return 0;
    }
    if (hdr[0] != 1) {
        set_err(err, err_cap, "unsupported object header version %u", hdr[0]);
        return -1;
    }
    uint32_t chunk0 = rd32(hdr + 8);
    if (chunk0 > H5SCAN_MAX_META_BYTES) {
        set_err(err, err_cap, "object header chunk too large");
        return -1;
    }
    c->version = 1;
    c->crt_order = 0;
    uint8_t *buf = (uint8_t *)malloc((size_t)chunk0 + 1);
    if (!buf) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    if (chunk0 > 0 && read_at(s, abs + 16, buf, (size_t)chunk0) != 0) {
        free(buf);
        set_err(err, err_cap, "cannot read object header v1 chunk 0");
        return -1;
    }
    if (oh_add_buf(c, buf) != 0) {
        free(buf);
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    if (parse_oh_chunk_v1(s, c, buf, (size_t)chunk0, err, err_cap) != 0) {
        oh_ctx_free(c);
        return -1;
    }
    while (c->cont_head < c->ncont) {
        uint64_t coff = c->cont_off[c->cont_head];
        uint64_t clen = c->cont_len[c->cont_head];
        c->cont_head++;
        if (clen > H5SCAN_MAX_META_BYTES) {
            set_err(err, err_cap, "bad object header continuation length");
            oh_ctx_free(c);
            return -1;
        }
        uint8_t *cbuf = (uint8_t *)malloc((size_t)clen + 1);
        if (!cbuf) {
            set_err(err, err_cap, "out of memory");
            oh_ctx_free(c);
            return -1;
        }
        if (clen > 0 && read_at(s, s->base + coff, cbuf, (size_t)clen) != 0) {
            free(cbuf);
            set_err(err, err_cap, "cannot read object header continuation");
            oh_ctx_free(c);
            return -1;
        }
        if (oh_add_buf(c, cbuf) != 0) {
            free(cbuf);
            set_err(err, err_cap, "out of memory");
            oh_ctx_free(c);
            return -1;
        }
        if (parse_oh_chunk_v1(s, c, cbuf, (size_t)clen, err, err_cap) != 0) {
            oh_ctx_free(c);
            return -1;
        }
    }
    return 0;
}

static int parse_dataspace(h5scan *s, const raw_msg *msg, obj_meta *m, char *err,
                           size_t err_cap) {
    const uint8_t *d = msg->data;
    const uint8_t *end = d + msg->size;
    if (msg->size < 4) {
        set_err(err, err_cap, "dataspace message too short");
        return -1;
    }
    uint8_t version = d[0];
    uint8_t rank = d[1];
    uint8_t flags = d[2];
    const uint8_t *p = d;
    uint8_t type = 1;
    if (version == 1) {
        if (msg->size < 8) {
            set_err(err, err_cap, "dataspace v1 message too short");
            return -1;
        }
        type = rank > 0 ? 1 : 0;
        p = d + 8;
    } else if (version == 2) {
        type = d[3];
        p = d + 4;
        if (type != 1 && rank > 0) {
            set_err(err, err_cap, "bad dataspace v2 rank/type");
            return -1;
        }
    } else {
        set_err(err, err_cap, "unsupported dataspace version %u", version);
        return -1;
    }
    if (rank > H5SCAN_MAX_RANK) {
        set_err(err, err_cap, "dataspace rank %u exceeds scanner limit %u", rank,
                (unsigned)H5SCAN_MAX_RANK);
        return -1;
    }
    m->has_dataspace = 1;
    m->ds_version = version;
    m->ds_type = type;
    m->rank = rank;
    for (unsigned i = 0; i < rank; i++) {
        uint64_t v = 0;
        if (dec_len(s, &p, end, &v) != 0) {
            set_err(err, err_cap, "dataspace dims truncated");
            return -1;
        }
        m->dims[i] = v;
    }
    if (flags & 1) {
        for (unsigned i = 0; i < rank; i++) {
            uint64_t v = 0;
            if (dec_len(s, &p, end, &v) != 0) {
                set_err(err, err_cap, "dataspace max dims truncated");
                return -1;
            }
            m->max_dims[i] = v;
        }
    } else {
        for (unsigned i = 0; i < rank; i++) m->max_dims[i] = m->dims[i];
    }
    if (version == 1 && (flags & 2)) {
        for (unsigned i = 0; i < rank; i++) {
            uint64_t v = 0;
            if (dec_len(s, &p, end, &v) != 0) {
                set_err(err, err_cap, "dataspace permutation truncated");
                return -1;
            }
        }
    }
    if (type == 0) {
        m->npoints = 1;
    } else if (type == 2) {
        m->npoints = 0;
    } else {
        uint64_t n = 1;
        for (unsigned i = 0; i < rank; i++) {
            if (mul_overflow_u64(n, m->dims[i], &n)) {
                set_err(err, err_cap, "dataspace element count overflow");
                return -1;
            }
        }
        m->npoints = n;
    }
    return 0;
}

static int parse_datatype(const raw_msg *msg, obj_meta *m, char *err, size_t err_cap) {
    if (msg->size < 8) {
        set_err(err, err_cap, "datatype message too short");
        return -1;
    }
    const uint8_t *d = msg->data;
    m->has_datatype = 1;
    m->dt_class = d[0] & 0x0f;
    m->dt_version = d[0] >> 4;
    m->dt_bitfield = (uint32_t)d[1] | ((uint32_t)d[2] << 8) | ((uint32_t)d[3] << 16);
    m->dt_size = rd32(d + 4);
    return 0;
}

static int parse_layout(h5scan *s, const raw_msg *msg, obj_meta *m, char *err,
                        size_t err_cap) {
    const uint8_t *d = msg->data;
    const uint8_t *end = d + msg->size;
    const uint8_t *p = d;
    if (msg->size < 2) {
        set_err(err, err_cap, "layout message too short");
        return -1;
    }
    uint8_t version = d[0];
    m->has_layout = 1;
    m->layout_version = version;
    m->idx_addr = H5SCAN_UNDEF;
    m->idx_type = H5SCAN_IDX_NONE;
    m->contig_addr = H5SCAN_UNDEF;
    m->contig_size = 0;
    m->compact_size = 0;
    m->raw_chunk_size = 0;
    m->layout_ndims = 0;
    if (version < 3) {
        if (msg->size < 8) {
            set_err(err, err_cap, "layout v%u message too short", version);
            return -1;
        }
        uint8_t ndims = d[1];
        uint8_t lclass = d[2];
        p = d + 8;
        if (ndims == 0 || ndims > H5SCAN_MAX_LAYOUT_DIMS) {
            set_err(err, err_cap, "bad layout dimensionality %u", ndims);
            return -1;
        }
        m->layout_class = lclass;
        if (lclass == 0) {
            if ((size_t)(end - p) < (size_t)ndims * 4 + 4) {
                set_err(err, err_cap, "compact layout truncated");
                return -1;
            }
            p += (size_t)ndims * 4;
            m->compact_size = rd32(p);
            p += 4;
        } else if (lclass == 1) {
            if (dec_addr(s, &p, end, &m->contig_addr) != 0) {
                set_err(err, err_cap, "contiguous layout address truncated");
                return -1;
            }
            if ((size_t)(end - p) < (size_t)ndims * 4) {
                set_err(err, err_cap, "contiguous layout dims truncated");
                return -1;
            }
            p += (size_t)ndims * 4;
        } else if (lclass == 2) {
            if (dec_addr(s, &p, end, &m->idx_addr) != 0) {
                set_err(err, err_cap, "chunked layout address truncated");
                return -1;
            }
            if (ndims < 2) {
                set_err(err, err_cap, "chunked layout dimensionality < 2");
                return -1;
            }
            if ((size_t)(end - p) < (size_t)ndims * 4) {
                set_err(err, err_cap, "chunked layout dims truncated");
                return -1;
            }
            m->layout_ndims = ndims;
            for (unsigned i = 0; i < ndims; i++) {
                m->layout_dims[i] = rd32(p);
                p += 4;
            }
            m->idx_type = H5SCAN_IDX_BTREE;
        } else {
            set_err(err, err_cap, "unsupported layout class %u", lclass);
            return -1;
        }
    } else if (version == 3 || version == 4 || version == 5) {
        uint8_t lclass = d[1];
        p = d + 2;
        m->layout_class = lclass;
        if (lclass == 0) {
            if ((size_t)(end - p) < 2) {
                set_err(err, err_cap, "compact layout truncated");
                return -1;
            }
            m->compact_size = rd16(p);
            p += 2;
        } else if (lclass == 1) {
            if (dec_addr(s, &p, end, &m->contig_addr) != 0 ||
                dec_len(s, &p, end, &m->contig_size) != 0) {
                set_err(err, err_cap, "contiguous layout truncated");
                return -1;
            }
        } else if (lclass == 2) {
            if (version == 3) {
                if (p >= end) {
                    set_err(err, err_cap, "chunked layout truncated");
                    return -1;
                }
                uint8_t ndims = *p++;
                if (ndims < 2 || ndims > H5SCAN_MAX_LAYOUT_DIMS) {
                    set_err(err, err_cap, "bad chunked layout dimensionality %u", ndims);
                    return -1;
                }
                if (dec_addr(s, &p, end, &m->idx_addr) != 0) {
                    set_err(err, err_cap, "chunked layout address truncated");
                    return -1;
                }
                if ((size_t)(end - p) < (size_t)ndims * 4) {
                    set_err(err, err_cap, "chunked layout dims truncated");
                    return -1;
                }
                m->layout_ndims = ndims;
                for (unsigned i = 0; i < ndims; i++) {
                    m->layout_dims[i] = rd32(p);
                    p += 4;
                }
                m->idx_type = H5SCAN_IDX_BTREE;
            } else {
                if ((size_t)(end - p) < 3) {
                    set_err(err, err_cap, "chunked layout v4 truncated");
                    return -1;
                }
                m->layout_flags = *p++;
                uint8_t ndims = *p++;
                uint8_t enc = *p++;
                if (ndims < 2 || ndims > H5SCAN_MAX_LAYOUT_DIMS) {
                    set_err(err, err_cap, "bad chunked layout v4 dimensionality %u", ndims);
                    return -1;
                }
                if (enc == 0 || enc > 8) {
                    set_err(err, err_cap, "bad chunked layout v4 dim width %u", enc);
                    return -1;
                }
                if ((size_t)(end - p) < (size_t)ndims * enc + 1) {
                    set_err(err, err_cap, "chunked layout v4 dims truncated");
                    return -1;
                }
                m->layout_ndims = ndims;
                for (unsigned i = 0; i < ndims; i++) {
                    m->layout_dims[i] = rd_var(p, enc);
                    p += enc;
                }
                uint8_t idx_type = *p++;
                m->idx_type = idx_type;
                switch (idx_type) {
                    case 0:
                        set_err(err, err_cap, "v1 B-tree index in v4 layout message");
                        return -1;
                    case 1:
                        if (m->layout_flags & 0x02) {
                            if (dec_len(s, &p, end, &m->single_nbytes) != 0 ||
                                (size_t)(end - p) < 4) {
                                set_err(err, err_cap, "single chunk info truncated");
                                return -1;
                            }
                            m->single_filter_mask = rd32(p);
                            p += 4;
                        }
                        break;
                    case 2:
                        break;
                    case 3:
                        if (p >= end) {
                            set_err(err, err_cap, "fixed array layout truncated");
                            return -1;
                        }
                        m->farray_page_bits = *p++;
                        break;
                    case 4:
                        if ((size_t)(end - p) < 5) {
                            set_err(err, err_cap, "extensible array layout truncated");
                            return -1;
                        }
                        for (unsigned k = 0; k < 5; k++) m->earray_params[k] = *p++;
                        break;
                    case 5:
                        if ((size_t)(end - p) < 8) {
                            set_err(err, err_cap, "v2 B-tree layout truncated");
                            return -1;
                        }
                        m->bt2_node_size = rd32(p);
                        p += 4;
                        m->bt2_split = *p++;
                        m->bt2_merge = *p++;
                        break;
                    default:
                        set_err(err, err_cap, "unknown chunk index type %u", idx_type);
                        return -1;
                }
                if (dec_addr(s, &p, end, &m->idx_addr) != 0) {
                    set_err(err, err_cap, "chunked layout v4 address truncated");
                    return -1;
                }
            }
        } else if (lclass == 3) {
            if (dec_addr(s, &p, end, &m->idx_addr) != 0 ||
                (size_t)(end - p) < 4) {
                set_err(err, err_cap, "virtual layout truncated");
                return -1;
            }
            p += 4;
        } else {
            set_err(err, err_cap, "unsupported layout class %u", lclass);
            return -1;
        }
    } else {
        set_err(err, err_cap, "unsupported layout message version %u", version);
        return -1;
    }
    if (m->layout_class == 2) {
        uint64_t prod = 1;
        for (unsigned i = 0; i < m->layout_ndims; i++) {
            if (m->layout_dims[i] == 0) {
                set_err(err, err_cap, "zero chunk dimension");
                return -1;
            }
            if (mul_overflow_u64(prod, m->layout_dims[i], &prod)) {
                set_err(err, err_cap, "chunk size overflow");
                return -1;
            }
        }
        m->elem_size = m->layout_dims[m->layout_ndims - 1];
        m->raw_chunk_size = prod;
        m->chunk_rank = m->layout_ndims - 1;
        for (unsigned i = 0; i < m->chunk_rank && i < H5SCAN_MAX_RANK; i++) {
            m->chunk_dims[i] = m->layout_dims[i];
        }
    }
    return 0;
}

static int parse_filter_pipeline(h5scan *s, const raw_msg *msg, obj_meta *m, char *err,
                                 size_t err_cap) {
    (void)s;
    const uint8_t *d = msg->data;
    const uint8_t *end = d + msg->size;
    const uint8_t *p = d;
    if (msg->size < 2) {
        set_err(err, err_cap, "filter pipeline message too short");
        return -1;
    }
    uint8_t version = d[0];
    uint8_t nf = d[1];
    p = d + 2;
    if (version == 1) {
        if (msg->size < 8) {
            set_err(err, err_cap, "filter pipeline v1 message too short");
            return -1;
        }
        p = d + 8;
    } else if (version != 2) {
        set_err(err, err_cap, "unsupported filter pipeline version %u", version);
        return -1;
    }
    if (nf > H5SCAN_MAX_FILTERS) {
        set_err(err, err_cap, "too many filters (%u)", nf);
        return -1;
    }
    m->has_filter = 1;
    m->filter_version = version;
    m->nfilters = nf;
    for (unsigned i = 0; i < nf; i++) {
        if ((size_t)(end - p) < 2) {
            set_err(err, err_cap, "filter pipeline truncated (id)");
            return -1;
        }
        uint16_t id = rd16(p);
        p += 2;
        uint16_t name_len = 0;
        if (version == 1 || id >= 256) {
            if ((size_t)(end - p) < 2) {
                set_err(err, err_cap, "filter pipeline truncated (name len)");
                return -1;
            }
            name_len = rd16(p);
            p += 2;
        }
        if ((size_t)(end - p) < 4) {
            set_err(err, err_cap, "filter pipeline truncated (flags/cd)");
            return -1;
        }
        uint16_t flags = rd16(p);
        p += 2;
        uint16_t ncd = rd16(p);
        p += 2;
        if ((size_t)(end - p) < name_len) {
            set_err(err, err_cap, "filter pipeline truncated (name)");
            return -1;
        }
        p += name_len;
        uint64_t cd_bytes = (uint64_t)ncd * 4;
        if ((uint64_t)(end - p) < cd_bytes) {
            set_err(err, err_cap, "filter pipeline truncated (client data)");
            return -1;
        }
        h5scan_filter *f = &m->filters[i];
        memset(f, 0, sizeof(*f));
        f->id = id;
        f->flags = flags;
        f->cd_n = ncd;
        for (unsigned k = 0; k < ncd && k < H5SCAN_MAX_CD; k++) {
            f->cd[k] = rd32(p + (size_t)k * 4);
        }
        p += cd_bytes;
        if (version == 1 && (ncd % 2)) {
            if ((size_t)(end - p) < 4) {
                set_err(err, err_cap, "filter pipeline truncated (padding)");
                return -1;
            }
            p += 4;
        }
    }
    return 0;
}

static int parse_symtab(h5scan *s, const raw_msg *msg, obj_meta *m, char *err,
                        size_t err_cap) {
    const uint8_t *p = msg->data;
    const uint8_t *end = p + msg->size;
    uint64_t bt = 0, hp = 0;
    if (dec_addr(s, &p, end, &bt) != 0 || dec_addr(s, &p, end, &hp) != 0) {
        set_err(err, err_cap, "symbol table message truncated");
        return -1;
    }
    m->has_symtab = 1;
    m->symtab_btree = bt;
    m->symtab_heap = hp;
    return 0;
}

static int parse_link_info(h5scan *s, const raw_msg *msg, obj_meta *m, char *err,
                           size_t err_cap) {
    const uint8_t *p = msg->data;
    const uint8_t *end = p + msg->size;
    if (msg->size < 2) {
        set_err(err, err_cap, "link info message too short");
        return -1;
    }
    uint8_t version = p[0];
    uint8_t flags = p[1];
    p += 2;
    if (version != 0) {
        set_err(err, err_cap, "unsupported link info version %u", version);
        return -1;
    }
    if (flags & 1) {
        if ((size_t)(end - p) < 8) {
            set_err(err, err_cap, "link info max creation index truncated");
            return -1;
        }
        p += 8;
    }
    uint64_t heap = 0, name_bt = 0, corder_bt = H5SCAN_UNDEF;
    if (dec_addr(s, &p, end, &heap) != 0 || dec_addr(s, &p, end, &name_bt) != 0) {
        set_err(err, err_cap, "link info addresses truncated");
        return -1;
    }
    if (flags & 2) {
        if (dec_addr(s, &p, end, &corder_bt) != 0) {
            set_err(err, err_cap, "link info creation order address truncated");
            return -1;
        }
    }
    m->has_link_info = 1;
    m->li_flags = flags;
    m->li_heap = heap;
    m->li_name_btree = name_bt;
    m->li_corder_btree = corder_bt;
    return 0;
}

static int parse_messages(h5scan *s, const oh_ctx *c, obj_meta *m, char *err,
                          size_t err_cap) {
    memset(m, 0, sizeof(*m));
    for (size_t i = 0; i < c->nmsgs; i++) {
        const raw_msg *msg = &c->msgs[i];
        if (msg->flags & 0x02) {
            if (msg->type == 1 || msg->type == 3 || msg->type == 8 || msg->type == 11) {
                set_err(err, err_cap, "shared object header message (type %u) unsupported",
                        (unsigned)msg->type);
                return -1;
            }
            continue;
        }
        switch (msg->type) {
            case 1:
                if (parse_dataspace(s, msg, m, err, err_cap) != 0) return -1;
                break;
            case 2:
                if (parse_link_info(s, msg, m, err, err_cap) != 0) return -1;
                break;
            case 3:
                if (parse_datatype(msg, m, err, err_cap) != 0) return -1;
                break;
            case 6:
                m->has_link_msg = 1;
                break;
            case 8:
                if (parse_layout(s, msg, m, err, err_cap) != 0) return -1;
                break;
            case 10:
                m->has_group_info = 1;
                break;
            case 11:
                if (parse_filter_pipeline(s, msg, m, err, err_cap) != 0) return -1;
                break;
            case 17:
                if (parse_symtab(s, msg, m, err, err_cap) != 0) return -1;
                break;
            default:
                break;
        }
    }
    return 0;
}

static int parse_link_msg(h5scan *s, const uint8_t *d, size_t n, char *name_out,
                          size_t name_cap, uint8_t *ltype_out, uint64_t *addr_out,
                          char *err, size_t err_cap) {
    if (n < 2) {
        set_err(err, err_cap, "link message too short");
        return -1;
    }
    if (d[0] != 1) {
        set_err(err, err_cap, "unsupported link message version %u", d[0]);
        return -1;
    }
    uint8_t flags = d[1];
    size_t pos = 2;
    uint8_t ltype = 0;
    if (flags & 0x08) {
        if (pos >= n) {
            set_err(err, err_cap, "link message truncated (type)");
            return -1;
        }
        ltype = d[pos++];
    }
    if (flags & 0x04) {
        if (pos + 8 > n) {
            set_err(err, err_cap, "link message truncated (creation order)");
            return -1;
        }
        pos += 8;
    }
    if (flags & 0x10) {
        if (pos >= n) {
            set_err(err, err_cap, "link message truncated (charset)");
            return -1;
        }
        pos++;
    }
    unsigned nlen_sz = 1u << (flags & 3u);
    if (pos + nlen_sz > n) {
        set_err(err, err_cap, "link message truncated (name length)");
        return -1;
    }
    uint64_t nlen = rd_var(d + pos, nlen_sz);
    pos += nlen_sz;
    if (nlen >= name_cap) {
        set_err(err, err_cap, "link name too long (%llu)", (unsigned long long)nlen);
        return -1;
    }
    if (pos + nlen > n) {
        set_err(err, err_cap, "link message truncated (name)");
        return -1;
    }
    memcpy(name_out, d + pos, (size_t)nlen);
    name_out[nlen] = '\0';
    pos += (size_t)nlen;
    *ltype_out = ltype;
    if (ltype != 0) {
        *addr_out = H5SCAN_UNDEF;
        return 0;
    }
    const uint8_t *p = d + pos;
    const uint8_t *end = d + n;
    uint64_t addr = H5SCAN_UNDEF;
    if (dec_addr(s, &p, end, &addr) != 0) {
        set_err(err, err_cap, "link message truncated (address)");
        return -1;
    }
    *addr_out = addr;
    return 0;
}

/* ---------------- fractal heap ---------------- */

typedef struct fh_meta {
    uint16_t id_len;
    uint16_t filter_len;
    uint8_t flags;
    uint32_t max_man_size;
    uint64_t huge_next_id;
    uint64_t huge_bt2_addr;
    uint64_t total_man_free;
    uint64_t fs_addr;
    uint64_t man_size;
    uint64_t man_alloc_size;
    uint64_t man_iter_off;
    uint64_t man_nobjs;
    uint64_t huge_size;
    uint64_t huge_nobjs;
    uint64_t tiny_size;
    uint64_t tiny_nobjs;
    uint16_t width;
    uint64_t start_block_size;
    uint64_t max_direct_size;
    uint16_t max_index;
    uint16_t start_root_rows;
    uint64_t root_block_addr;
    uint16_t curr_root_rows;
    unsigned start_bits;
    unsigned first_row_bits;
    unsigned max_root_rows;
    unsigned max_direct_bits;
    unsigned max_direct_rows;
    unsigned heap_off_size;
    unsigned heap_len_size;
    uint64_t num_id_first_row;
    uint64_t *row_block_size;
    uint64_t *row_block_off;
    uint64_t heap_addr;
} fh_meta;

static void fh_meta_free(fh_meta *fh) {
    free(fh->row_block_size);
    free(fh->row_block_off);
    memset(fh, 0, sizeof(*fh));
}

static int fh_parse_header(h5scan *s, uint64_t heap_addr, fh_meta *fh, char *err,
                           size_t err_cap) {
    memset(fh, 0, sizeof(*fh));
    fh->heap_addr = heap_addr;
    size_t fixed = 4 + 1 + 2 + 2 + 1 + 4 + s->len_size + s->off_size + s->len_size +
                   s->off_size + 8 * s->len_size + 2 + s->len_size + s->len_size + 2 + 2 +
                   s->off_size + 2;
    if (fixed > 4096) {
        set_err(err, err_cap, "fractal heap header too large");
        return -1;
    }
    uint8_t buf[4096];
    if (read_at(s, s->base + heap_addr, buf, fixed) != 0) {
        set_err(err, err_cap, "cannot read fractal heap header");
        return -1;
    }
    if (memcmp(buf, "FRHP", 4) != 0) {
        set_err(err, err_cap, "bad fractal heap header signature");
        return -1;
    }
    const uint8_t *p = buf + 4;
    const uint8_t *end = buf + fixed;
    if (*p++ != 0) {
        set_err(err, err_cap, "unsupported fractal heap version");
        return -1;
    }
    fh->id_len = rd16(p);
    p += 2;
    fh->filter_len = rd16(p);
    p += 2;
    fh->flags = *p++;
    fh->max_man_size = rd32(p);
    p += 4;
    if (dec_len(s, &p, end, &fh->huge_next_id) != 0 ||
        dec_addr(s, &p, end, &fh->huge_bt2_addr) != 0 ||
        dec_len(s, &p, end, &fh->total_man_free) != 0 ||
        dec_addr(s, &p, end, &fh->fs_addr) != 0 ||
        dec_len(s, &p, end, &fh->man_size) != 0 ||
        dec_len(s, &p, end, &fh->man_alloc_size) != 0 ||
        dec_len(s, &p, end, &fh->man_iter_off) != 0 ||
        dec_len(s, &p, end, &fh->man_nobjs) != 0 ||
        dec_len(s, &p, end, &fh->huge_size) != 0 ||
        dec_len(s, &p, end, &fh->huge_nobjs) != 0 ||
        dec_len(s, &p, end, &fh->tiny_size) != 0 ||
        dec_len(s, &p, end, &fh->tiny_nobjs) != 0) {
        set_err(err, err_cap, "fractal heap header truncated");
        return -1;
    }
    if ((size_t)(end - p) < 2 + s->len_size + s->len_size + 2 + 2 + s->off_size + 2) {
        set_err(err, err_cap, "fractal heap dtable truncated");
        return -1;
    }
    fh->width = rd16(p);
    p += 2;
    if (dec_len(s, &p, end, &fh->start_block_size) != 0 ||
        dec_len(s, &p, end, &fh->max_direct_size) != 0) {
        set_err(err, err_cap, "fractal heap dtable sizes truncated");
        return -1;
    }
    fh->max_index = rd16(p);
    p += 2;
    fh->start_root_rows = rd16(p);
    p += 2;
    if (dec_addr(s, &p, end, &fh->root_block_addr) != 0) {
        set_err(err, err_cap, "fractal heap root address truncated");
        return -1;
    }
    fh->curr_root_rows = rd16(p);
    p += 2;
    if (fh->filter_len > 0) {
        set_err(err, err_cap, "filtered fractal heap unsupported");
        return -1;
    }
    if (fh->width == 0 || (fh->width & (fh->width - 1)) != 0 ||
        fh->start_block_size == 0 || fh->max_direct_size == 0) {
        set_err(err, err_cap, "bad fractal heap dtable parameters");
        return -1;
    }
    fh->start_bits = floor_log2_u64(fh->start_block_size);
    fh->first_row_bits = fh->start_bits + floor_log2_u64(fh->width);
    if (fh->max_index < fh->first_row_bits) {
        set_err(err, err_cap, "bad fractal heap max index");
        return -1;
    }
    fh->max_root_rows = (fh->max_index - fh->first_row_bits) + 1;
    fh->max_direct_bits = floor_log2_u64(fh->max_direct_size);
    if (fh->max_direct_bits < fh->start_bits) {
        set_err(err, err_cap, "bad fractal heap direct size");
        return -1;
    }
    fh->max_direct_rows = (fh->max_direct_bits - fh->start_bits) + 2;
    fh->num_id_first_row = fh->start_block_size * fh->width;
    fh->heap_off_size = (fh->max_index + 7) / 8;
    unsigned max_dir_blk_off_size = (fh->max_direct_bits + 7) / 8;
    unsigned len_enc = limit_enc_size(fh->max_man_size);
    fh->heap_len_size = max_dir_blk_off_size < len_enc ? max_dir_blk_off_size : len_enc;
    if (fh->max_root_rows > 64) {
        set_err(err, err_cap, "fractal heap too many rows");
        return -1;
    }
    fh->row_block_size = (uint64_t *)calloc(fh->max_root_rows, sizeof(uint64_t));
    fh->row_block_off = (uint64_t *)calloc(fh->max_root_rows, sizeof(uint64_t));
    if (!fh->row_block_size || !fh->row_block_off) {
        set_err(err, err_cap, "out of memory");
        fh_meta_free(fh);
        return -1;
    }
    uint64_t tmp = fh->start_block_size;
    uint64_t acc = fh->start_block_size * fh->width;
    fh->row_block_size[0] = fh->start_block_size;
    fh->row_block_off[0] = 0;
    for (unsigned u = 1; u < fh->max_root_rows; u++) {
        fh->row_block_size[u] = tmp;
        fh->row_block_off[u] = acc;
        tmp *= 2;
        acc *= 2;
    }
    return 0;
}

static void fh_dtable_lookup(const fh_meta *fh, uint64_t off, unsigned *row,
                             unsigned *col) {
    if (off < fh->num_id_first_row) {
        *row = 0;
        *col = (unsigned)(off / fh->start_block_size);
    } else {
        unsigned high_bit = floor_log2_u64(off);
        uint64_t off_mask = (uint64_t)1 << high_bit;
        *row = (high_bit - fh->first_row_bits) + 1;
        *col = (unsigned)((off - off_mask) / fh->row_block_size[*row]);
    }
}

static int fh_read_indirect(h5scan *s, const fh_meta *fh, uint64_t addr,
                            unsigned nrows, uint64_t *block_off_out,
                            uint64_t *entries_out, char *err, size_t err_cap) {
    if (nrows == 0 || nrows > fh->max_root_rows) {
        set_err(err, err_cap, "bad fractal heap indirect block rows");
        return -1;
    }
    size_t nent = (size_t)nrows * fh->width;
    size_t hdr_size = 4 + 1 + s->off_size + fh->heap_off_size;
    size_t total = hdr_size + nent * s->off_size + 4;
    if (total > H5SCAN_MAX_META_BYTES) {
        set_err(err, err_cap, "fractal heap indirect block too large");
        return -1;
    }
    uint8_t *buf = (uint8_t *)malloc(total);
    if (!buf) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    if (read_at(s, s->base + addr, buf, total) != 0) {
        free(buf);
        set_err(err, err_cap, "cannot read fractal heap indirect block");
        return -1;
    }
    if (memcmp(buf, "FHIB", 4) != 0) {
        free(buf);
        set_err(err, err_cap, "bad fractal heap indirect block signature");
        return -1;
    }
    const uint8_t *p = buf + 4;
    const uint8_t *end = buf + total;
    if (*p++ != 0) {
        free(buf);
        set_err(err, err_cap, "unsupported fractal heap indirect block version");
        return -1;
    }
    uint64_t heap_addr = 0;
    if (dec_addr(s, &p, end, &heap_addr) != 0 || heap_addr != fh->heap_addr) {
        free(buf);
        set_err(err, err_cap, "fractal heap indirect block heap address mismatch");
        return -1;
    }
    if ((size_t)(end - p) < fh->heap_off_size) {
        free(buf);
        set_err(err, err_cap, "fractal heap indirect block offset truncated");
        return -1;
    }
    uint64_t boff = rd_var(p, fh->heap_off_size);
    p += fh->heap_off_size;
    if (block_off_out) *block_off_out = boff;
    for (size_t i = 0; i < nent; i++) {
        uint64_t a = 0;
        if (dec_addr(s, &p, end, &a) != 0) {
            free(buf);
            set_err(err, err_cap, "fractal heap indirect entries truncated");
            return -1;
        }
        if (entries_out) entries_out[i] = a;
    }
    free(buf);
    return 0;
}

static int fh_read_object(h5scan *s, const fh_meta *fh, const uint8_t *id,
                          size_t id_len, uint8_t *out, size_t out_cap, size_t *out_len,
                          char *err, size_t err_cap) {
    if (id_len < 1) {
        set_err(err, err_cap, "empty fractal heap ID");
        return -1;
    }
    uint8_t b0 = id[0];
    if ((b0 >> 6) != 0) {
        set_err(err, err_cap, "unsupported fractal heap ID version");
        return -1;
    }
    unsigned type = (b0 >> 4) & 3u;
    if (type == 2) {
        uint64_t len;
        const uint8_t *data;
        if (id_len <= 18) {
            len = (uint64_t)(b0 & 0x0f) + 1;
            data = id + 1;
        } else {
            if (id_len < 2) {
                set_err(err, err_cap, "tiny fractal heap ID truncated");
                return -1;
            }
            len = (((uint64_t)(b0 & 0x0f) << 8) | id[1]) + 1;
            data = id + 2;
        }
        if (len > id_len - (size_t)(data - id)) {
            set_err(err, err_cap, "tiny fractal heap ID length mismatch");
            return -1;
        }
        if (len > out_cap) {
            set_err(err, err_cap, "fractal heap object buffer too small");
            return -1;
        }
        memcpy(out, data, (size_t)len);
        *out_len = (size_t)len;
        return 0;
    }
    if (type != 0) {
        set_err(err, err_cap, "huge fractal heap objects unsupported");
        return -1;
    }
    if (id_len < 1 + fh->heap_off_size + fh->heap_len_size) {
        set_err(err, err_cap, "managed fractal heap ID truncated");
        return -1;
    }
    uint64_t off = rd_var(id + 1, fh->heap_off_size);
    uint64_t len = rd_var(id + 1 + fh->heap_off_size, fh->heap_len_size);
    if (off == 0 || len == 0 || len > fh->max_direct_size || len > fh->max_man_size) {
        set_err(err, err_cap, "bad managed fractal heap object offset/length");
        return -1;
    }
    uint64_t dblock_addr = H5SCAN_UNDEF;
    uint64_t dblock_size = 0;
    uint64_t dblock_off = 0;
    if (fh->curr_root_rows == 0) {
        dblock_addr = fh->root_block_addr;
        dblock_size = fh->start_block_size;
        dblock_off = 0;
    } else {
        uint64_t iblock_addr = fh->root_block_addr;
        unsigned iblock_nrows = fh->curr_root_rows;
        uint64_t iblock_off = 0;
        uint64_t *entries = NULL;
        for (unsigned iter = 0; iter < 64; iter++) {
            unsigned row = 0, col = 0;
            if (off < iblock_off) {
                free(entries);
                set_err(err, err_cap, "fractal heap offset below block");
                return -1;
            }
            fh_dtable_lookup(fh, off - iblock_off, &row, &col);
            if (row >= fh->max_root_rows || col >= fh->width) {
                free(entries);
                set_err(err, err_cap, "fractal heap row/col out of range");
                return -1;
            }
            size_t nent = (size_t)iblock_nrows * fh->width;
            uint64_t *new_entries = (uint64_t *)malloc(nent * sizeof(uint64_t));
            if (!new_entries) {
                free(entries);
                set_err(err, err_cap, "out of memory");
                return -1;
            }
            uint64_t boff = 0;
            if (fh_read_indirect(s, fh, iblock_addr, iblock_nrows, &boff, new_entries,
                                 err, err_cap) != 0) {
                free(new_entries);
                free(entries);
                return -1;
            }
            free(entries);
            entries = new_entries;
            if (boff != iblock_off) {
                free(entries);
                set_err(err, err_cap, "fractal heap indirect block offset mismatch");
                return -1;
            }
            if (row < fh->max_direct_rows) {
                size_t entry = (size_t)row * fh->width + col;
                if (entry >= nent) {
                    free(entries);
                    set_err(err, err_cap, "fractal heap entry out of range");
                    return -1;
                }
                dblock_addr = entries[entry];
                dblock_size = fh->row_block_size[row];
                dblock_off = iblock_off + fh->row_block_off[row] +
                             (uint64_t)col * fh->row_block_size[row];
                free(entries);
                entries = NULL;
                break;
            }
            unsigned child_rows =
                (floor_log2_u64(fh->row_block_size[row]) - fh->first_row_bits) + 1;
            size_t entry = (size_t)row * fh->width + col;
            if (entry >= nent) {
                free(entries);
                set_err(err, err_cap, "fractal heap indirect entry out of range");
                return -1;
            }
            uint64_t child_addr = entries[entry];
            free(entries);
            entries = NULL;
            if (child_addr == H5SCAN_UNDEF) {
                set_err(err, err_cap, "fractal heap child indirect block undefined");
                return -1;
            }
            iblock_addr = child_addr;
            iblock_nrows = child_rows;
            iblock_off = iblock_off + fh->row_block_off[row] +
                         (uint64_t)col * fh->row_block_size[row];
        }
        if (entries) free(entries);
        if (dblock_addr == H5SCAN_UNDEF) {
            set_err(err, err_cap, "fractal heap direct block not located");
            return -1;
        }
    }
    if (dblock_addr == H5SCAN_UNDEF) {
        set_err(err, err_cap, "fractal heap direct block undefined");
        return -1;
    }
    size_t overhead = 4 + 1 + s->off_size + fh->heap_off_size + ((fh->flags & 2) ? 4 : 0);
    if (off < dblock_off || off - dblock_off < overhead || off - dblock_off + len > dblock_size) {
        set_err(err, err_cap, "fractal heap object outside direct block");
        return -1;
    }
    uint8_t dhdr[64];
    if (overhead > sizeof(dhdr)) {
        set_err(err, err_cap, "fractal heap direct block overhead too large");
        return -1;
    }
    if (read_at(s, s->base + dblock_addr, dhdr, overhead) != 0) {
        set_err(err, err_cap, "cannot read fractal heap direct block header");
        return -1;
    }
    if (memcmp(dhdr, "FHDB", 4) != 0) {
        set_err(err, err_cap, "bad fractal heap direct block signature");
        return -1;
    }
    const uint8_t *dp = dhdr + 4;
    const uint8_t *dend = dhdr + overhead;
    if (*dp++ != 0) {
        set_err(err, err_cap, "unsupported fractal heap direct block version");
        return -1;
    }
    uint64_t dheap = 0;
    if (dec_addr(s, &dp, dend, &dheap) != 0 || dheap != fh->heap_addr) {
        set_err(err, err_cap, "fractal heap direct block heap address mismatch");
        return -1;
    }
    if ((size_t)(dend - dp) < fh->heap_off_size) {
        set_err(err, err_cap, "fractal heap direct block offset truncated");
        return -1;
    }
    uint64_t dboff = rd_var(dp, fh->heap_off_size);
    if (dboff != dblock_off) {
        set_err(err, err_cap, "fractal heap direct block offset mismatch");
        return -1;
    }
    if (len > out_cap) {
        set_err(err, err_cap, "fractal heap object buffer too small");
        return -1;
    }
    if (read_at(s, s->base + dblock_addr + (off - dblock_off), out, (size_t)len) != 0) {
        set_err(err, err_cap, "cannot read fractal heap object");
        return -1;
    }
    *out_len = (size_t)len;
    return 0;
}

/* ---------------- v2 B-tree ---------------- */

typedef int (*bt2_rec_cb)(const uint8_t *rec, size_t rec_size, void *udata, char *err,
                          size_t err_cap);

typedef struct bt2_meta {
    uint8_t type;
    uint32_t node_size;
    uint16_t record_size;
    uint16_t depth;
    uint64_t root_addr;
    uint16_t root_nrec;
    uint64_t root_all_nrec;
    uint8_t max_nrec_size;
    uint32_t max_nrec[H5SCAN_MAX_BT_DEPTH + 1];
    uint64_t cum_max_nrec[H5SCAN_MAX_BT_DEPTH + 1];
    uint8_t cum_size[H5SCAN_MAX_BT_DEPTH + 1];
} bt2_meta;

static int bt2_parse_header(h5scan *s, uint64_t addr, bt2_meta *bt, char *err,
                            size_t err_cap) {
    memset(bt, 0, sizeof(*bt));
    size_t hdr_size = 4 + 1 + 1 + 4 + 2 + 2 + 1 + 1 + s->off_size + 2 + s->len_size + 4;
    if (hdr_size > 256) {
        set_err(err, err_cap, "v2 B-tree header too large");
        return -1;
    }
    uint8_t buf[256];
    if (read_at(s, s->base + addr, buf, hdr_size) != 0) {
        set_err(err, err_cap, "cannot read v2 B-tree header");
        return -1;
    }
    if (memcmp(buf, "BTHD", 4) != 0) {
        set_err(err, err_cap, "bad v2 B-tree header signature");
        return -1;
    }
    const uint8_t *p = buf + 4;
    const uint8_t *end = buf + hdr_size;
    if (*p++ != 0) {
        set_err(err, err_cap, "unsupported v2 B-tree version");
        return -1;
    }
    bt->type = *p++;
    bt->node_size = rd32(p);
    p += 4;
    bt->record_size = rd16(p);
    p += 2;
    bt->depth = rd16(p);
    p += 2;
    p += 2; /* split/merge percent */
    if (dec_addr(s, &p, end, &bt->root_addr) != 0) {
        set_err(err, err_cap, "v2 B-tree root address truncated");
        return -1;
    }
    bt->root_nrec = rd16(p);
    p += 2;
    if (dec_len(s, &p, end, &bt->root_all_nrec) != 0) {
        set_err(err, err_cap, "v2 B-tree record count truncated");
        return -1;
    }
    if (bt->node_size < 10 || bt->record_size == 0 || bt->depth > H5SCAN_MAX_BT_DEPTH) {
        set_err(err, err_cap, "bad v2 B-tree header parameters");
        return -1;
    }
    bt->max_nrec[0] = (bt->node_size - 10) / bt->record_size;
    bt->cum_max_nrec[0] = bt->max_nrec[0];
    bt->cum_size[0] = 0;
    bt->max_nrec_size = (uint8_t)limit_enc_size(bt->max_nrec[0]);
    if (bt->max_nrec[0] == 0) {
        set_err(err, err_cap, "v2 B-tree node too small for records");
        return -1;
    }
    for (unsigned u = 1; u <= bt->depth; u++) {
        uint64_t ptr_size = s->off_size + bt->max_nrec_size + bt->cum_size[u - 1];
        if (bt->node_size < 10 + ptr_size) {
            set_err(err, err_cap, "v2 B-tree node too small for pointers");
            return -1;
        }
        bt->max_nrec[u] =
            (uint32_t)((bt->node_size - (10 + ptr_size)) / (bt->record_size + ptr_size));
        bt->cum_max_nrec[u] =
            ((uint64_t)bt->max_nrec[u] + 1) * bt->cum_max_nrec[u - 1] + bt->max_nrec[u];
        bt->cum_size[u] = (uint8_t)limit_enc_size(bt->cum_max_nrec[u]);
    }
    return 0;
}

static int bt2_iterate_node(h5scan *s, const bt2_meta *bt, uint64_t addr, unsigned depth,
                            uint16_t nrec, bt2_rec_cb cb, void *udata, char *err,
                            size_t err_cap) {
    if (addr == H5SCAN_UNDEF) return 0;
    if (nrec > bt->max_nrec[depth]) {
        set_err(err, err_cap, "v2 B-tree node record count %u exceeds max %u", nrec,
                bt->max_nrec[depth]);
        return -1;
    }
    if (bt->node_size > H5SCAN_MAX_META_BYTES) {
        set_err(err, err_cap, "v2 B-tree node too large");
        return -1;
    }
    uint8_t *buf = (uint8_t *)malloc(bt->node_size);
    if (!buf) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    if (read_at(s, s->base + addr, buf, bt->node_size) != 0) {
        free(buf);
        set_err(err, err_cap, "cannot read v2 B-tree node");
        return -1;
    }
    const uint8_t *p = buf;
    const uint8_t *end = buf + bt->node_size;
    if (depth == 0) {
        if (memcmp(p, "BTLF", 4) != 0) {
            free(buf);
            set_err(err, err_cap, "bad v2 B-tree leaf signature");
            return -1;
        }
        p += 4;
        if (*p++ != 0 || *p++ != bt->type) {
            free(buf);
            set_err(err, err_cap, "bad v2 B-tree leaf version/type");
            return -1;
        }
        if ((size_t)(end - p) < (size_t)nrec * bt->record_size + 4) {
            free(buf);
            set_err(err, err_cap, "v2 B-tree leaf records truncated");
            return -1;
        }
        for (unsigned i = 0; i < nrec; i++) {
            if (cb(p + (size_t)i * bt->record_size, bt->record_size, udata, err,
                   err_cap) != 0) {
                free(buf);
                return -1;
            }
        }
        free(buf);
        return 0;
    }
    if (memcmp(p, "BTIN", 4) != 0) {
        free(buf);
        set_err(err, err_cap, "bad v2 B-tree internal signature");
        return -1;
    }
    p += 4;
    if (*p++ != 0 || *p++ != bt->type) {
        free(buf);
        set_err(err, err_cap, "bad v2 B-tree internal version/type");
        return -1;
    }
    const uint8_t *recs = p;
    if ((size_t)(end - recs) < (size_t)nrec * bt->record_size) {
        free(buf);
        set_err(err, err_cap, "v2 B-tree internal records truncated");
        return -1;
    }
    p = recs + (size_t)nrec * bt->record_size;
    uint64_t *child_addr = (uint64_t *)calloc((size_t)nrec + 1, sizeof(uint64_t));
    uint16_t *child_nrec = (uint16_t *)calloc((size_t)nrec + 1, sizeof(uint16_t));
    if (!child_addr || !child_nrec) {
        free(child_addr);
        free(child_nrec);
        free(buf);
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    for (unsigned i = 0; i <= nrec; i++) {
        uint64_t ca = 0;
        if (dec_addr(s, &p, end, &ca) != 0 ||
            (size_t)(end - p) < bt->max_nrec_size) {
            free(child_addr);
            free(child_nrec);
            free(buf);
            set_err(err, err_cap, "v2 B-tree internal pointer truncated");
            return -1;
        }
        uint64_t cn = rd_var(p, bt->max_nrec_size);
        p += bt->max_nrec_size;
        if (depth > 1) {
            if ((size_t)(end - p) < bt->cum_size[depth - 1]) {
                free(child_addr);
                free(child_nrec);
                free(buf);
                set_err(err, err_cap, "v2 B-tree internal total count truncated");
                return -1;
            }
            p += bt->cum_size[depth - 1];
        }
        child_addr[i] = ca;
        child_nrec[i] = (uint16_t)cn;
    }
    int rc = 0;
    for (unsigned i = 0; i < nrec && rc == 0; i++) {
        rc = bt2_iterate_node(s, bt, child_addr[i], depth - 1, child_nrec[i], cb, udata,
                              err, err_cap);
        if (rc == 0) {
            rc = cb(recs + (size_t)i * bt->record_size, bt->record_size, udata, err,
                    err_cap);
        }
    }
    if (rc == 0) {
        rc = bt2_iterate_node(s, bt, child_addr[nrec], depth - 1, child_nrec[nrec], cb,
                              udata, err, err_cap);
    }
    free(child_addr);
    free(child_nrec);
    free(buf);
    return rc;
}

static int bt2_iterate(h5scan *s, uint64_t addr, bt2_rec_cb cb, void *udata, char *err,
                       size_t err_cap) {
    bt2_meta bt;
    if (bt2_parse_header(s, addr, &bt, err, err_cap) != 0) return -1;
    if (bt.root_addr == H5SCAN_UNDEF || bt.root_nrec == 0) return 0;
    return bt2_iterate_node(s, &bt, bt.root_addr, bt.depth, bt.root_nrec, cb, udata, err,
                            err_cap);
}

/* ---------------- chunk enumeration ---------------- */

static int chunk_vec_push(chunk_vec *cv, const h5scan_chunk *ci, char *err,
                          size_t err_cap) {
    if (cv->n == cv->cap) {
        uint64_t ncap = cv->cap ? cv->cap * 2 : 64;
        h5scan_chunk *p = (h5scan_chunk *)realloc(cv->items, (size_t)ncap * sizeof(*p));
        if (!p) {
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        cv->items = p;
        cv->cap = ncap;
    }
    cv->items[cv->n++] = *ci;
    return 0;
}

static void chunk_index_to_offset(uint64_t idx, unsigned rank, const uint64_t *chunk_dims,
                                  const uint64_t *max_chunks, uint64_t *offsets) {
    uint64_t rem = idx;
    for (int i = (int)rank - 1; i >= 0; i--) {
        uint64_t radix = max_chunks[i];
        uint64_t scaled;
        if (radix == H5SCAN_UNDEF) {
            scaled = rem;
            rem = 0;
        } else {
            scaled = rem % radix;
            rem /= radix;
        }
        offsets[i] = scaled * chunk_dims[i];
    }
}

static int chunk_btree_walk(h5scan *s, const obj_meta *m, uint64_t addr, unsigned depth,
                            chunk_vec *cv, char *err, size_t err_cap) {
    if (depth > H5SCAN_MAX_BT_DEPTH) {
        set_err(err, err_cap, "chunk B-tree too deep");
        return -1;
    }
    if (addr == H5SCAN_UNDEF) return 0;
    uint8_t hdr[8 + 2 * 8];
    size_t hdr_len = 8 + 2 * (size_t)s->off_size;
    if (hdr_len > sizeof(hdr)) {
        set_err(err, err_cap, "bad offset size");
        return -1;
    }
    if (read_at(s, s->base + addr, hdr, hdr_len) != 0) {
        set_err(err, err_cap, "cannot read chunk B-tree node");
        return -1;
    }
    if (memcmp(hdr, "TREE", 4) != 0) {
        set_err(err, err_cap, "bad chunk B-tree signature");
        return -1;
    }
    uint8_t ntype = hdr[4];
    uint8_t level = hdr[5];
    uint16_t used = rd16(hdr + 6);
    if (ntype != 1) {
        set_err(err, err_cap, "chunk B-tree node type %u != 1", ntype);
        return -1;
    }
    unsigned ndims = m->layout_ndims;
    size_t key_size = 8 + 8 * (size_t)ndims;
    size_t node_size = hdr_len + (size_t)used * (key_size + s->off_size) + key_size;
    if (node_size > H5SCAN_MAX_META_BYTES) {
        set_err(err, err_cap, "chunk B-tree node too large");
        return -1;
    }
    uint8_t *buf = (uint8_t *)malloc(node_size);
    if (!buf) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    if (read_at(s, s->base + addr, buf, node_size) != 0) {
        free(buf);
        set_err(err, err_cap, "cannot read chunk B-tree node body");
        return -1;
    }
    const uint8_t *p = buf + hdr_len;
    const uint8_t *end = buf + node_size;
    if (level == 0) {
        for (unsigned i = 0; i < used; i++) {
            if ((size_t)(end - p) < key_size + s->off_size) {
                free(buf);
                set_err(err, err_cap, "chunk B-tree leaf truncated");
                return -1;
            }
            uint32_t nbytes = rd32(p);
            uint32_t fmask = rd32(p + 4);
            h5scan_chunk ci;
            memset(&ci, 0, sizeof(ci));
            for (unsigned j = 0; j < ndims; j++) {
                uint64_t raw_off = rd64(p + 8 + 8 * (size_t)j);
                if (j < m->rank) ci.offset[j] = raw_off;
            }
            p += key_size;
            uint64_t child = 0;
            const uint8_t *cp = p;
            if (dec_addr(s, &cp, end, &child) != 0) {
                free(buf);
                set_err(err, err_cap, "chunk B-tree child truncated");
                return -1;
            }
            p += s->off_size;
            ci.addr = (child == H5SCAN_UNDEF) ? H5SCAN_UNDEF : s->base + child;
            ci.size = nbytes;
            ci.raw_size = m->raw_chunk_size;
            ci.filter_mask = fmask;
            if (chunk_vec_push(cv, &ci, err, err_cap) != 0) {
                free(buf);
                return -1;
            }
        }
        free(buf);
        return 0;
    }
    uint64_t *children = (uint64_t *)calloc(used ? used : 1, sizeof(uint64_t));
    if (!children) {
        free(buf);
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    for (unsigned i = 0; i < used; i++) {
        if ((size_t)(end - p) < key_size + s->off_size) {
            free(children);
            free(buf);
            set_err(err, err_cap, "chunk B-tree internal truncated");
            return -1;
        }
        p += key_size;
        const uint8_t *cp = p;
        if (dec_addr(s, &cp, end, &children[i]) != 0) {
            free(children);
            free(buf);
            set_err(err, err_cap, "chunk B-tree child address truncated");
            return -1;
        }
        p += s->off_size;
    }
    free(buf);
    int rc = 0;
    for (unsigned i = 0; i < used && rc == 0; i++) {
        rc = chunk_btree_walk(s, m, children[i], depth + 1, cv, err, err_cap);
    }
    free(children);
    return rc;
}

static int decode_chunk_element(const uint8_t *p, size_t avail, h5scan *s, int filtered,
                                unsigned chunk_size_len, uint64_t raw_chunk_size,
                                uint64_t *addr_out, uint64_t *size_out,
                                uint32_t *fmask_out, char *err, size_t err_cap) {
    const uint8_t *q = p;
    const uint8_t *end = p + avail;
    uint64_t addr = H5SCAN_UNDEF;
    if (dec_addr(s, &q, end, &addr) != 0) {
        set_err(err, err_cap, "chunk index element address truncated");
        return -1;
    }
    uint64_t nbytes = raw_chunk_size;
    uint32_t fmask = 0;
    if (filtered) {
        if ((size_t)(end - q) < chunk_size_len + 4) {
            set_err(err, err_cap, "chunk index filtered element truncated");
            return -1;
        }
        nbytes = rd_var(q, chunk_size_len);
        q += chunk_size_len;
        fmask = rd32(q);
        q += 4;
    }
    *addr_out = addr;
    *size_out = nbytes;
    *fmask_out = fmask;
    return 0;
}

static int farray_enumerate(h5scan *s, const obj_meta *m, chunk_vec *cv, char *err,
                            size_t err_cap) {
    uint64_t fa_addr = m->idx_addr;
    size_t hdr_size = 4 + 1 + 1 + 1 + 1 + s->len_size + s->off_size + 4;
    if (hdr_size > 256) {
        set_err(err, err_cap, "fixed array header too large");
        return -1;
    }
    uint8_t hdr[256];
    if (read_at(s, s->base + fa_addr, hdr, hdr_size) != 0) {
        set_err(err, err_cap, "cannot read fixed array header");
        return -1;
    }
    if (memcmp(hdr, "FAHD", 4) != 0) {
        set_err(err, err_cap, "bad fixed array header signature");
        return -1;
    }
    const uint8_t *p = hdr + 4;
    const uint8_t *end = hdr + hdr_size;
    if (*p++ != 0) {
        set_err(err, err_cap, "unsupported fixed array version");
        return -1;
    }
    uint8_t client_id = *p++;
    uint8_t entry_size = *p++;
    uint8_t page_bits = *p++;
    uint64_t nelmts = 0;
    if (dec_len(s, &p, end, &nelmts) != 0) {
        set_err(err, err_cap, "fixed array element count truncated");
        return -1;
    }
    uint64_t dblk_addr = H5SCAN_UNDEF;
    if (dec_addr(s, &p, end, &dblk_addr) != 0) {
        set_err(err, err_cap, "fixed array data block address truncated");
        return -1;
    }
    if (dblk_addr == H5SCAN_UNDEF || nelmts == 0) return 0;
    int filtered = m->nfilters > 0;
    if ((client_id == 1) != filtered) {
        set_err(err, err_cap, "fixed array client id %u mismatches filter count %u",
                client_id, m->nfilters);
        return -1;
    }
    if (entry_size < s->off_size + (filtered ? 4 : 0)) {
        set_err(err, err_cap, "fixed array entry size too small");
        return -1;
    }
    unsigned chunk_size_len = filtered ? (unsigned)(entry_size - s->off_size - 4) : 0;
    uint64_t page_nelmts = (uint64_t)1 << page_bits;
    uint64_t npages = (nelmts > page_nelmts) ? ((nelmts + page_nelmts - 1) / page_nelmts) : 0;
    size_t prefix_size = 4 + 1 + 1 + s->off_size;
    size_t page_init_size = npages ? (size_t)((npages + 7) / 8) : 0;
    uint64_t max_chunks[H5SCAN_MAX_RANK];
    for (unsigned i = 0; i < m->rank; i++) {
        if (m->max_dims[i] == H5SCAN_UNDEF) {
            max_chunks[i] = H5SCAN_UNDEF;
        } else {
            max_chunks[i] = (m->max_dims[i] + m->chunk_dims[i] - 1) / m->chunk_dims[i];
        }
    }
    if (npages == 0) {
        size_t total = prefix_size + (size_t)nelmts * entry_size + 4;
        if (total > H5SCAN_MAX_META_BYTES) {
            set_err(err, err_cap, "fixed array data block too large");
            return -1;
        }
        uint8_t *buf = (uint8_t *)malloc(total);
        if (!buf) {
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        if (read_at(s, s->base + dblk_addr, buf, total) != 0) {
            free(buf);
            set_err(err, err_cap, "cannot read fixed array data block");
            return -1;
        }
        if (memcmp(buf, "FADB", 4) != 0) {
            free(buf);
            set_err(err, err_cap, "bad fixed array data block signature");
            return -1;
        }
        const uint8_t *ep = buf + prefix_size;
        for (uint64_t i = 0; i < nelmts; i++) {
            uint64_t addr = H5SCAN_UNDEF, nbytes = m->raw_chunk_size;
            uint32_t fmask = 0;
            if (decode_chunk_element(ep + (size_t)i * entry_size, entry_size, s, filtered,
                                     chunk_size_len, m->raw_chunk_size, &addr, &nbytes,
                                     &fmask, err, err_cap) != 0) {
                free(buf);
                return -1;
            }
            if (addr == H5SCAN_UNDEF) continue;
            h5scan_chunk ci;
            memset(&ci, 0, sizeof(ci));
            ci.addr = s->base + addr;
            ci.size = nbytes;
            ci.raw_size = m->raw_chunk_size;
            ci.filter_mask = fmask;
            chunk_index_to_offset(i, m->rank, m->chunk_dims, max_chunks, ci.offset);
            if (chunk_vec_push(cv, &ci, err, err_cap) != 0) {
                free(buf);
                return -1;
            }
        }
        free(buf);
        return 0;
    }
    size_t dblk_prefix = prefix_size + page_init_size + 4;
    uint8_t *prefix = (uint8_t *)malloc(dblk_prefix);
    if (!prefix) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    if (read_at(s, s->base + dblk_addr, prefix, dblk_prefix) != 0) {
        free(prefix);
        set_err(err, err_cap, "cannot read fixed array data block prefix");
        return -1;
    }
    if (memcmp(prefix, "FADB", 4) != 0) {
        free(prefix);
        set_err(err, err_cap, "bad fixed array data block signature");
        return -1;
    }
    const uint8_t *bitmap = prefix + prefix_size;
    uint64_t page_size = page_nelmts * entry_size + 4;
    for (uint64_t pg = 0; pg < npages; pg++) {
        if (!bit_get_msb(bitmap, pg)) continue;
        uint64_t first = pg * page_nelmts;
        uint64_t cnt = nelmts - first;
        if (cnt > page_nelmts) cnt = page_nelmts;
        uint64_t page_addr = dblk_addr + dblk_prefix + pg * page_size;
        size_t bytes = (size_t)cnt * entry_size;
        uint8_t *pbuf = (uint8_t *)malloc(bytes);
        if (!pbuf) {
            free(prefix);
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        if (read_at(s, s->base + page_addr, pbuf, bytes) != 0) {
            free(pbuf);
            free(prefix);
            set_err(err, err_cap, "cannot read fixed array data block page");
            return -1;
        }
        for (uint64_t j = 0; j < cnt; j++) {
            uint64_t addr = H5SCAN_UNDEF, nbytes = m->raw_chunk_size;
            uint32_t fmask = 0;
            if (decode_chunk_element(pbuf + (size_t)j * entry_size, entry_size, s,
                                     filtered, chunk_size_len, m->raw_chunk_size, &addr,
                                     &nbytes, &fmask, err, err_cap) != 0) {
                free(pbuf);
                free(prefix);
                return -1;
            }
            if (addr == H5SCAN_UNDEF) continue;
            h5scan_chunk ci;
            memset(&ci, 0, sizeof(ci));
            ci.addr = s->base + addr;
            ci.size = nbytes;
            ci.raw_size = m->raw_chunk_size;
            ci.filter_mask = fmask;
            chunk_index_to_offset(first + j, m->rank, m->chunk_dims, max_chunks, ci.offset);
            if (chunk_vec_push(cv, &ci, err, err_cap) != 0) {
                free(pbuf);
                free(prefix);
                return -1;
            }
        }
        free(pbuf);
    }
    free(prefix);
    return 0;
}

typedef struct earray_meta {
    uint8_t client_id;
    uint8_t raw_elmt_size;
    uint8_t max_nelmts_bits;
    uint8_t idx_blk_elmts;
    uint8_t data_blk_min_elmts;
    uint8_t sup_blk_min_data_ptrs;
    uint8_t max_dblk_page_nelmts_bits;
    uint64_t nsuper_blks;
    uint64_t super_blk_size;
    uint64_t ndata_blks;
    uint64_t data_blk_size;
    uint64_t max_idx_set;
    uint64_t nelmts;
    uint64_t idx_blk_addr;
    unsigned nsblks;
    unsigned iblock_nsblks;
    unsigned arr_off_size;
    uint64_t dblk_page_nelmts;
    uint64_t *sblk_ndblks;
    uint64_t *sblk_dblk_nelmts;
    uint64_t *sblk_start_idx;
    uint64_t *sblk_start_dblk;
    uint64_t *iblock_dblk_addrs;
    size_t n_iblock_dblk_addrs;
    uint64_t *iblock_sblk_addrs;
    size_t n_iblock_sblk_addrs;
    uint8_t *iblock_elmts;
    size_t iblock_elmts_bytes;
} earray_meta;

static void earray_meta_free(earray_meta *ea) {
    free(ea->sblk_ndblks);
    free(ea->sblk_dblk_nelmts);
    free(ea->sblk_start_idx);
    free(ea->sblk_start_dblk);
    free(ea->iblock_dblk_addrs);
    free(ea->iblock_sblk_addrs);
    free(ea->iblock_elmts);
    memset(ea, 0, sizeof(*ea));
}

static int earray_read_dblock_elem(h5scan *s, const earray_meta *ea, uint64_t dblk_addr,
                                   uint64_t nelmts_blk, uint64_t elem_in_blk,
                                   const uint8_t *page_init, uint64_t dblk_idx,
                                   uint64_t *page_init_idx_out, uint8_t *elem_out,
                                   char *err, size_t err_cap) {
    size_t prefix = 4 + 1 + 1 + s->off_size + ea->arr_off_size;
    if (nelmts_blk > ea->dblk_page_nelmts) {
        uint64_t npages = nelmts_blk / ea->dblk_page_nelmts;
        uint64_t page_idx = elem_in_blk / ea->dblk_page_nelmts;
        uint64_t page_elem = elem_in_blk % ea->dblk_page_nelmts;
        uint64_t page_init_idx = dblk_idx * npages + page_idx;
        if (page_init_idx_out) *page_init_idx_out = page_init_idx;
        if (page_init && !bit_get_msb(page_init, page_init_idx)) {
            memset(elem_out, 0, ea->raw_elmt_size);
            return 0;
        }
        uint64_t page_size = ea->dblk_page_nelmts * ea->raw_elmt_size + 4;
        uint64_t page_addr = dblk_addr + prefix + page_idx * page_size;
        if (read_at(s, s->base + page_addr + page_elem * ea->raw_elmt_size, elem_out,
                    ea->raw_elmt_size) != 0) {
            set_err(err, err_cap, "cannot read extensible array data block page");
            return -1;
        }
        return 0;
    }
    if (page_init_idx_out) *page_init_idx_out = 0;
    if (read_at(s, s->base + dblk_addr + prefix + elem_in_blk * ea->raw_elmt_size,
                elem_out, ea->raw_elmt_size) != 0) {
        set_err(err, err_cap, "cannot read extensible array data block element");
        return -1;
    }
    return 0;
}

static int earray_enumerate(h5scan *s, const obj_meta *m, chunk_vec *cv, char *err,
                            size_t err_cap) {
    earray_meta ea;
    memset(&ea, 0, sizeof(ea));
    size_t hdr_size = 4 + 1 + 1 + 6 + 6 * (size_t)s->len_size + s->off_size + 4;
    if (hdr_size > 512) {
        set_err(err, err_cap, "extensible array header too large");
        return -1;
    }
    uint8_t hdr[512];
    if (read_at(s, s->base + m->idx_addr, hdr, hdr_size) != 0) {
        set_err(err, err_cap, "cannot read extensible array header");
        return -1;
    }
    if (memcmp(hdr, "EAHD", 4) != 0) {
        set_err(err, err_cap, "bad extensible array header signature");
        return -1;
    }
    const uint8_t *p = hdr + 4;
    const uint8_t *end = hdr + hdr_size;
    if (*p++ != 0) {
        set_err(err, err_cap, "unsupported extensible array version");
        return -1;
    }
    ea.client_id = *p++;
    ea.raw_elmt_size = *p++;
    ea.max_nelmts_bits = *p++;
    ea.idx_blk_elmts = *p++;
    ea.data_blk_min_elmts = *p++;
    ea.sup_blk_min_data_ptrs = *p++;
    ea.max_dblk_page_nelmts_bits = *p++;
    if (dec_len(s, &p, end, &ea.nsuper_blks) != 0 ||
        dec_len(s, &p, end, &ea.super_blk_size) != 0 ||
        dec_len(s, &p, end, &ea.ndata_blks) != 0 ||
        dec_len(s, &p, end, &ea.data_blk_size) != 0 ||
        dec_len(s, &p, end, &ea.max_idx_set) != 0 ||
        dec_len(s, &p, end, &ea.nelmts) != 0 ||
        dec_addr(s, &p, end, &ea.idx_blk_addr) != 0) {
        set_err(err, err_cap, "extensible array header truncated");
        return -1;
    }
    if (ea.idx_blk_addr == H5SCAN_UNDEF || ea.nelmts == 0) {
        earray_meta_free(&ea);
        return 0;
    }
    if (ea.raw_elmt_size < s->off_size || ea.data_blk_min_elmts == 0 ||
        ea.sup_blk_min_data_ptrs == 0 || ea.max_nelmts_bits == 0) {
        set_err(err, err_cap, "bad extensible array parameters");
        earray_meta_free(&ea);
        return -1;
    }
    int filtered = m->nfilters > 0;
    if ((ea.client_id == 1) != filtered) {
        set_err(err, err_cap, "extensible array client id %u mismatches filter count %u",
                ea.client_id, m->nfilters);
        earray_meta_free(&ea);
        return -1;
    }
    unsigned chunk_size_len = filtered ? (unsigned)(ea.raw_elmt_size - s->off_size - 4) : 0;
    ea.nsblks = 1 + (ea.max_nelmts_bits - floor_log2_u64(ea.data_blk_min_elmts));
    ea.dblk_page_nelmts = (uint64_t)1 << ea.max_dblk_page_nelmts_bits;
    ea.arr_off_size = (ea.max_nelmts_bits + 7) / 8;
    ea.iblock_nsblks = 2 * floor_log2_u64(ea.sup_blk_min_data_ptrs);
    ea.n_iblock_dblk_addrs = 2 * ((size_t)ea.sup_blk_min_data_ptrs - 1);
    if (ea.nsblks < ea.iblock_nsblks) {
        set_err(err, err_cap, "bad extensible array superblock count");
        earray_meta_free(&ea);
        return -1;
    }
    ea.n_iblock_sblk_addrs = ea.nsblks - ea.iblock_nsblks;
    ea.sblk_ndblks = (uint64_t *)calloc(ea.nsblks, sizeof(uint64_t));
    ea.sblk_dblk_nelmts = (uint64_t *)calloc(ea.nsblks, sizeof(uint64_t));
    ea.sblk_start_idx = (uint64_t *)calloc(ea.nsblks, sizeof(uint64_t));
    ea.sblk_start_dblk = (uint64_t *)calloc(ea.nsblks, sizeof(uint64_t));
    if (!ea.sblk_ndblks || !ea.sblk_dblk_nelmts || !ea.sblk_start_idx ||
        !ea.sblk_start_dblk) {
        set_err(err, err_cap, "out of memory");
        earray_meta_free(&ea);
        return -1;
    }
    uint64_t start_idx = 0, start_dblk = 0;
    for (unsigned u = 0; u < ea.nsblks; u++) {
        ea.sblk_ndblks[u] = (uint64_t)1 << (u / 2);
        ea.sblk_dblk_nelmts[u] =
            ((uint64_t)1 << ((u + 1) / 2)) * ea.data_blk_min_elmts;
        ea.sblk_start_idx[u] = start_idx;
        ea.sblk_start_dblk[u] = start_dblk;
        start_idx += ea.sblk_ndblks[u] * ea.sblk_dblk_nelmts[u];
        start_dblk += ea.sblk_ndblks[u];
    }
    size_t iblock_size = 4 + 1 + 1 + s->off_size +
                         (size_t)ea.idx_blk_elmts * ea.raw_elmt_size +
                         ea.n_iblock_dblk_addrs * s->off_size +
                         ea.n_iblock_sblk_addrs * s->off_size + 4;
    if (iblock_size > H5SCAN_MAX_META_BYTES) {
        set_err(err, err_cap, "extensible array index block too large");
        earray_meta_free(&ea);
        return -1;
    }
    uint8_t *ibuf = (uint8_t *)malloc(iblock_size);
    if (!ibuf) {
        set_err(err, err_cap, "out of memory");
        earray_meta_free(&ea);
        return -1;
    }
    if (read_at(s, s->base + ea.idx_blk_addr, ibuf, iblock_size) != 0) {
        free(ibuf);
        set_err(err, err_cap, "cannot read extensible array index block");
        earray_meta_free(&ea);
        return -1;
    }
    if (memcmp(ibuf, "EAIB", 4) != 0) {
        free(ibuf);
        set_err(err, err_cap, "bad extensible array index block signature");
        earray_meta_free(&ea);
        return -1;
    }
    const uint8_t *ip = ibuf + 4;
    const uint8_t *iend = ibuf + iblock_size;
    if (*ip++ != 0) {
        free(ibuf);
        set_err(err, err_cap, "unsupported extensible array index block version");
        earray_meta_free(&ea);
        return -1;
    }
    ip++; /* client id */
    uint64_t hdr_addr = 0;
    if (dec_addr(s, &ip, iend, &hdr_addr) != 0) {
        free(ibuf);
        set_err(err, err_cap, "extensible array index block header address truncated");
        earray_meta_free(&ea);
        return -1;
    }
    ea.iblock_elmts_bytes = (size_t)ea.idx_blk_elmts * ea.raw_elmt_size;
    ea.iblock_elmts = (uint8_t *)malloc(ea.iblock_elmts_bytes ? ea.iblock_elmts_bytes : 1);
    ea.iblock_dblk_addrs =
        (uint64_t *)calloc(ea.n_iblock_dblk_addrs ? ea.n_iblock_dblk_addrs : 1,
                           sizeof(uint64_t));
    ea.iblock_sblk_addrs =
        (uint64_t *)calloc(ea.n_iblock_sblk_addrs ? ea.n_iblock_sblk_addrs : 1,
                           sizeof(uint64_t));
    if (!ea.iblock_elmts || !ea.iblock_dblk_addrs || !ea.iblock_sblk_addrs) {
        free(ibuf);
        set_err(err, err_cap, "out of memory");
        earray_meta_free(&ea);
        return -1;
    }
    if (ea.iblock_elmts_bytes) memcpy(ea.iblock_elmts, ip, ea.iblock_elmts_bytes);
    ip += ea.iblock_elmts_bytes;
    for (size_t i = 0; i < ea.n_iblock_dblk_addrs; i++) {
        if (dec_addr(s, &ip, iend, &ea.iblock_dblk_addrs[i]) != 0) {
            free(ibuf);
            set_err(err, err_cap, "extensible array index block data addresses truncated");
            earray_meta_free(&ea);
            return -1;
        }
    }
    for (size_t i = 0; i < ea.n_iblock_sblk_addrs; i++) {
        if (dec_addr(s, &ip, iend, &ea.iblock_sblk_addrs[i]) != 0) {
            free(ibuf);
            set_err(err, err_cap, "extensible array index block superblock addresses truncated");
            earray_meta_free(&ea);
            return -1;
        }
    }
    free(ibuf);
    uint64_t max_chunks[H5SCAN_MAX_RANK];
    for (unsigned i = 0; i < m->rank; i++) {
        if (m->max_dims[i] == H5SCAN_UNDEF) {
            max_chunks[i] = H5SCAN_UNDEF;
        } else {
            max_chunks[i] = (m->max_dims[i] + m->chunk_dims[i] - 1) / m->chunk_dims[i];
        }
    }
    uint8_t elem[64];
    if (ea.raw_elmt_size > sizeof(elem)) {
        set_err(err, err_cap, "extensible array element too large");
        earray_meta_free(&ea);
        return -1;
    }
    for (uint64_t idx = 0; idx < ea.nelmts; idx++) {
        if (idx >= ea.max_idx_set) continue;
        const uint8_t *ep = NULL;
        if (idx < ea.idx_blk_elmts) {
            ep = ea.iblock_elmts + (size_t)idx * ea.raw_elmt_size;
        } else {
            uint64_t rel = idx - ea.idx_blk_elmts;
            unsigned sblk_idx = floor_log2_u64(rel / ea.data_blk_min_elmts + 1);
            if (sblk_idx >= ea.nsblks) {
                set_err(err, err_cap, "extensible array superblock index out of range");
                earray_meta_free(&ea);
                return -1;
            }
            uint64_t elmt_idx = idx - (ea.idx_blk_elmts + ea.sblk_start_idx[sblk_idx]);
            uint64_t dblk_addr = H5SCAN_UNDEF;
            uint64_t dblk_nelmts = ea.sblk_dblk_nelmts[sblk_idx];
            uint64_t dblk_idx = 0;
            uint64_t elem_in_blk = 0;
            const uint8_t *page_init = NULL;
            uint8_t *sblock_buf = NULL;
            if (sblk_idx < ea.iblock_nsblks) {
                dblk_idx = ea.sblk_start_dblk[sblk_idx] + elmt_idx / dblk_nelmts;
                if (dblk_idx >= ea.n_iblock_dblk_addrs) {
                    set_err(err, err_cap, "extensible array data block index out of range");
                    earray_meta_free(&ea);
                    return -1;
                }
                dblk_addr = ea.iblock_dblk_addrs[dblk_idx];
                elem_in_blk = elmt_idx % dblk_nelmts;
            } else {
                size_t sblk_off = sblk_idx - ea.iblock_nsblks;
                uint64_t sblk_addr = ea.iblock_sblk_addrs[sblk_off];
                if (sblk_addr == H5SCAN_UNDEF) continue;
                uint64_t ndblks = ea.sblk_ndblks[sblk_idx];
                uint64_t dblk_npages = (dblk_nelmts > ea.dblk_page_nelmts)
                                           ? (dblk_nelmts / ea.dblk_page_nelmts)
                                           : 0;
                size_t page_init_size =
                    dblk_npages ? (size_t)((dblk_npages + 7) / 8) : 0;
                size_t sblk_size = 4 + 1 + 1 + s->off_size + ea.arr_off_size +
                                   (size_t)ndblks * page_init_size +
                                   (size_t)ndblks * s->off_size + 4;
                if (sblk_size > H5SCAN_MAX_META_BYTES) {
                    set_err(err, err_cap, "extensible array superblock too large");
                    earray_meta_free(&ea);
                    return -1;
                }
                sblock_buf = (uint8_t *)malloc(sblk_size);
                if (!sblock_buf) {
                    set_err(err, err_cap, "out of memory");
                    earray_meta_free(&ea);
                    return -1;
                }
                if (read_at(s, s->base + sblk_addr, sblock_buf, sblk_size) != 0) {
                    free(sblock_buf);
                    set_err(err, err_cap, "cannot read extensible array superblock");
                    earray_meta_free(&ea);
                    return -1;
                }
                if (memcmp(sblock_buf, "EASB", 4) != 0) {
                    free(sblock_buf);
                    set_err(err, err_cap, "bad extensible array superblock signature");
                    earray_meta_free(&ea);
                    return -1;
                }
                const uint8_t *sp = sblock_buf + 4;
                const uint8_t *send = sblock_buf + sblk_size;
                sp++; /* version */
                sp++; /* client id */
                uint64_t shdr = 0;
                if (dec_addr(s, &sp, send, &shdr) != 0 ||
                    (size_t)(send - sp) < ea.arr_off_size) {
                    free(sblock_buf);
                    set_err(err, err_cap, "extensible array superblock truncated");
                    earray_meta_free(&ea);
                    return -1;
                }
                sp += ea.arr_off_size;
                page_init = sp;
                sp += (size_t)ndblks * page_init_size;
                dblk_idx = elmt_idx / dblk_nelmts;
                if (dblk_idx >= ndblks) {
                    free(sblock_buf);
                    set_err(err, err_cap, "extensible array superblock data block index out of range");
                    earray_meta_free(&ea);
                    return -1;
                }
                if (dec_addr(s, &sp, send, &dblk_addr) != 0) {
                    free(sblock_buf);
                    set_err(err, err_cap, "extensible array superblock data address truncated");
                    earray_meta_free(&ea);
                    return -1;
                }
                /* re-read the selected data block address (we only decoded the first) */
                {
                    const uint8_t *dp = page_init + (size_t)ndblks * page_init_size;
                    for (uint64_t k = 0; k < dblk_idx; k++) {
                        uint64_t tmpa = 0;
                        if (dec_addr(s, &dp, send, &tmpa) != 0) {
                            free(sblock_buf);
                            set_err(err, err_cap, "extensible array superblock data addresses truncated");
                            earray_meta_free(&ea);
                            return -1;
                        }
                    }
                    if (dec_addr(s, &dp, send, &dblk_addr) != 0) {
                        free(sblock_buf);
                        set_err(err, err_cap, "extensible array superblock data address truncated");
                        earray_meta_free(&ea);
                        return -1;
                    }
                }
                elem_in_blk = elmt_idx % dblk_nelmts;
                if (dblk_addr == H5SCAN_UNDEF) {
                    free(sblock_buf);
                    continue;
                }
                uint64_t page_init_idx = 0;
                if (earray_read_dblock_elem(s, &ea, dblk_addr, dblk_nelmts, elem_in_blk,
                                            page_init, dblk_idx, &page_init_idx, elem,
                                            err, err_cap) != 0) {
                    free(sblock_buf);
                    earray_meta_free(&ea);
                    return -1;
                }
                free(sblock_buf);
                ep = elem;
            }
            if (ep == NULL) {
                if (dblk_addr == H5SCAN_UNDEF) continue;
                if (earray_read_dblock_elem(s, &ea, dblk_addr, dblk_nelmts, elem_in_blk,
                                            NULL, dblk_idx, NULL, elem, err, err_cap) != 0) {
                    earray_meta_free(&ea);
                    return -1;
                }
                ep = elem;
            }
        }
        uint64_t addr = H5SCAN_UNDEF, nbytes = m->raw_chunk_size;
        uint32_t fmask = 0;
        if (decode_chunk_element(ep, ea.raw_elmt_size, s, filtered, chunk_size_len,
                                 m->raw_chunk_size, &addr, &nbytes, &fmask, err,
                                 err_cap) != 0) {
            earray_meta_free(&ea);
            return -1;
        }
        if (addr == H5SCAN_UNDEF) continue;
        h5scan_chunk ci;
        memset(&ci, 0, sizeof(ci));
        ci.addr = s->base + addr;
        ci.size = nbytes;
        ci.raw_size = m->raw_chunk_size;
        ci.filter_mask = fmask;
        chunk_index_to_offset(idx, m->rank, m->chunk_dims, max_chunks, ci.offset);
        if (chunk_vec_push(cv, &ci, err, err_cap) != 0) {
            earray_meta_free(&ea);
            return -1;
        }
    }
    earray_meta_free(&ea);
    return 0;
}

typedef struct bt2_chunk_ctx {
    h5scan *s;
    const obj_meta *m;
    chunk_vec *cv;
    int filtered;
    unsigned chunk_size_len;
} bt2_chunk_ctx;

static int bt2_chunk_cb(const uint8_t *rec, size_t rec_size, void *udata, char *err,
                        size_t err_cap) {
    bt2_chunk_ctx *ctx = (bt2_chunk_ctx *)udata;
    const obj_meta *m = ctx->m;
    const uint8_t *p = rec;
    const uint8_t *end = rec + rec_size;
    uint64_t addr = H5SCAN_UNDEF;
    if (dec_addr(ctx->s, &p, end, &addr) != 0) {
        set_err(err, err_cap, "v2 B-tree chunk record address truncated");
        return -1;
    }
    uint64_t nbytes = m->raw_chunk_size;
    uint32_t fmask = 0;
    if (ctx->filtered) {
        if ((size_t)(end - p) < ctx->chunk_size_len + 4) {
            set_err(err, err_cap, "v2 B-tree chunk record truncated");
            return -1;
        }
        nbytes = rd_var(p, ctx->chunk_size_len);
        p += ctx->chunk_size_len;
        fmask = rd32(p);
        p += 4;
    }
    if ((size_t)(end - p) < (size_t)m->rank * 8) {
        set_err(err, err_cap, "v2 B-tree chunk record offsets truncated");
        return -1;
    }
    h5scan_chunk ci;
    memset(&ci, 0, sizeof(ci));
    ci.addr = (addr == H5SCAN_UNDEF) ? H5SCAN_UNDEF : ctx->s->base + addr;
    ci.size = nbytes;
    ci.raw_size = m->raw_chunk_size;
    ci.filter_mask = fmask;
    for (unsigned i = 0; i < m->rank; i++) {
        uint64_t scaled = rd64(p + 8 * (size_t)i);
        ci.offset[i] = scaled * m->chunk_dims[i];
    }
    return chunk_vec_push(ctx->cv, &ci, err, err_cap);
}

static int bt2_chunk_enumerate(h5scan *s, const obj_meta *m, chunk_vec *cv, char *err,
                               size_t err_cap) {
    bt2_chunk_ctx ctx;
    ctx.s = s;
    ctx.m = m;
    ctx.cv = cv;
    ctx.filtered = m->nfilters > 0;
    ctx.chunk_size_len =
        ctx.filtered ? (1 + ((floor_log2_u64(m->raw_chunk_size) + 8) / 8)) : 0;
    if (ctx.chunk_size_len > 8) ctx.chunk_size_len = 8;
    return bt2_iterate(s, m->idx_addr, bt2_chunk_cb, &ctx, err, err_cap);
}

static int enumerate_chunks(h5scan *s, const obj_meta *m, chunk_vec *cv, char *err,
                            size_t err_cap) {
    memset(cv, 0, sizeof(*cv));
    if (m->layout_class != 2 || m->idx_addr == H5SCAN_UNDEF) return 0;
    switch (m->idx_type) {
        case H5SCAN_IDX_BTREE:
            return chunk_btree_walk(s, m, m->idx_addr, 0, cv, err, err_cap);
        case H5SCAN_IDX_SINGLE: {
            h5scan_chunk ci;
            memset(&ci, 0, sizeof(ci));
            ci.addr = s->base + m->idx_addr;
            ci.size = (m->layout_flags & 0x02) ? m->single_nbytes : m->raw_chunk_size;
            ci.raw_size = m->raw_chunk_size;
            ci.filter_mask = (m->layout_flags & 0x02) ? m->single_filter_mask : 0;
            return chunk_vec_push(cv, &ci, err, err_cap);
        }
        case H5SCAN_IDX_IMPLICIT: {
            uint64_t nchunks_dim[H5SCAN_MAX_RANK];
            uint64_t total = 1;
            for (unsigned i = 0; i < m->rank; i++) {
                nchunks_dim[i] = (m->dims[i] + m->chunk_dims[i] - 1) / m->chunk_dims[i];
                if (mul_overflow_u64(total, nchunks_dim[i], &total)) {
                    set_err(err, err_cap, "implicit chunk count overflow");
                    return -1;
                }
            }
            for (uint64_t idx = 0; idx < total; idx++) {
                h5scan_chunk ci;
                memset(&ci, 0, sizeof(ci));
                ci.addr = s->base + m->idx_addr + idx * m->raw_chunk_size;
                ci.size = m->raw_chunk_size;
                ci.raw_size = m->raw_chunk_size;
                uint64_t rem = idx;
                for (int i = (int)m->rank - 1; i >= 0; i--) {
                    uint64_t scaled = rem % nchunks_dim[i];
                    rem /= nchunks_dim[i];
                    ci.offset[i] = scaled * m->chunk_dims[i];
                }
                if (chunk_vec_push(cv, &ci, err, err_cap) != 0) return -1;
            }
            return 0;
        }
        case H5SCAN_IDX_FARRAY:
            return farray_enumerate(s, m, cv, err, err_cap);
        case H5SCAN_IDX_EARRAY:
            return earray_enumerate(s, m, cv, err, err_cap);
        case H5SCAN_IDX_BT2:
            return bt2_chunk_enumerate(s, m, cv, err, err_cap);
        default:
            set_err(err, err_cap, "unsupported chunk index type %u", m->idx_type);
            return -1;
    }
}

/* ---------------- dataset / group traversal ---------------- */

static int add_dataset(h5scan *s, const obj_meta *m, const char *path, char *err,
                       size_t err_cap) {
    chunk_vec cv;
    if (enumerate_chunks(s, m, &cv, err, err_cap) != 0) {
        free(cv.items);
        return -1;
    }
    h5scan_dataset ds;
    memset(&ds, 0, sizeof(ds));
    ds.dtype_class = m->dt_class;
    ds.dtype_size = m->dt_size;
    ds.dtype_version = m->dt_version;
    ds.dtype_bitfield = m->dt_bitfield;
    ds.rank = m->rank;
    for (unsigned i = 0; i < m->rank; i++) {
        ds.dims[i] = m->dims[i];
        ds.max_dims[i] = m->max_dims[i];
    }
    ds.layout = m->layout_class;
    ds.layout_version = m->layout_version;
    ds.chunk_index_type = (m->layout_class == 2) ? m->idx_type : H5SCAN_IDX_NONE;
    ds.nfilters = m->nfilters;
    ds.elem_size = (m->layout_class == 2) ? m->elem_size : m->dt_size;
    ds.contig_offset = H5SCAN_UNDEF;
    ds.contig_size = 0;
    if (m->layout_class == 2) {
        ds.chunk_rank = m->layout_ndims - 1;
        for (unsigned i = 0; i < ds.chunk_rank; i++) ds.chunk_dims[i] = m->layout_dims[i];
        uint64_t total = 0;
        for (uint64_t i = 0; i < cv.n; i++) total += cv.items[i].size;
        ds.storage_size = total;
    } else if (m->layout_class == 1) {
        uint64_t csize = 0;
        if (mul_overflow_u64(m->npoints, m->dt_size, &csize)) {
            free(cv.items);
            set_err(err, err_cap, "contiguous size overflow");
            return -1;
        }
        ds.contig_size = csize;
        ds.contig_offset = (m->contig_addr == H5SCAN_UNDEF) ? H5SCAN_UNDEF
                                                           : s->base + m->contig_addr;
        ds.storage_size = (m->contig_addr == H5SCAN_UNDEF) ? 0 : csize;
    } else if (m->layout_class == 0) {
        ds.storage_size = m->compact_size;
    } else {
        ds.storage_size = 0;
    }
    if (s->ndatasets == s->datasets_cap) {
        uint64_t ncap = s->datasets_cap ? s->datasets_cap * 2 : 64;
        ds_rec *p = (ds_rec *)realloc(s->datasets, (size_t)ncap * sizeof(*p));
        if (!p) {
            free(cv.items);
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        s->datasets = p;
        s->datasets_cap = ncap;
    }
    if (s->nchunks + cv.n > s->chunks_cap) {
        uint64_t ncap = s->chunks_cap ? s->chunks_cap * 2 : 256;
        while (ncap < s->nchunks + cv.n) ncap *= 2;
        h5scan_chunk *p = (h5scan_chunk *)realloc(s->chunks, (size_t)ncap * sizeof(*p));
        if (!p) {
            free(cv.items);
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        s->chunks = p;
        s->chunks_cap = ncap;
    }
    if (s->nfilters + m->nfilters > s->filters_cap) {
        uint64_t ncap = s->filters_cap ? s->filters_cap * 2 : 64;
        while (ncap < s->nfilters + m->nfilters) ncap *= 2;
        h5scan_filter *p = (h5scan_filter *)realloc(s->filters, (size_t)ncap * sizeof(*p));
        if (!p) {
            free(cv.items);
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        s->filters = p;
        s->filters_cap = ncap;
    }
    uint32_t filter_offset = (uint32_t)s->nfilters;
    for (uint32_t k = 0; k < m->nfilters; k++) {
        s->filters[s->nfilters + k] = m->filters[k];
    }
    s->nfilters += m->nfilters;
    ds.chunk_offset = s->nchunks;
    ds.nchunks = cv.n;
    for (uint64_t i = 0; i < cv.n; i++) {
        cv.items[i].index = (uint32_t)i;
        s->chunks[s->nchunks + i] = cv.items[i];
    }
    s->nchunks += cv.n;
    char *pcopy = (char *)malloc(strlen(path) + 1);
    if (!pcopy) {
        free(cv.items);
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    strcpy(pcopy, path);
    s->datasets[s->ndatasets].ds = ds;
    s->datasets[s->ndatasets].path = pcopy;
    s->datasets[s->ndatasets].filter_offset = filter_offset;
    s->ndatasets++;
    free(cv.items);
    return 0;
}

static int walk_object(h5scan *s, uint64_t oh_addr, const char *path, unsigned depth,
                       char *err, size_t err_cap);

static int visit_link(h5scan *s, const char *name, uint64_t target_oh,
                      const char *parent_path, unsigned depth, char *err, size_t err_cap) {
    if (target_oh == H5SCAN_UNDEF) return 0;
    char child[H5SCAN_MAX_PATH];
    int n;
    if (parent_path[0] == '\0') {
        n = snprintf(child, sizeof(child), "/%s", name);
    } else {
        n = snprintf(child, sizeof(child), "%s/%s", parent_path, name);
    }
    if (n < 0 || (size_t)n >= sizeof(child)) {
        set_err(err, err_cap, "object path too long");
        return -1;
    }
    return walk_object(s, target_oh, child, depth + 1, err, err_cap);
}

static int stab_btree_walk(h5scan *s, uint64_t addr, const uint8_t *heap_data,
                           uint64_t heap_size, link_vec *lv, unsigned depth, char *err,
                           size_t err_cap) {
    if (depth > H5SCAN_MAX_BT_DEPTH) {
        set_err(err, err_cap, "group B-tree too deep");
        return -1;
    }
    if (addr == H5SCAN_UNDEF) return 0;
    size_t hdr_len = 8 + 2 * (size_t)s->off_size;
    uint8_t hdr[32];
    if (hdr_len > sizeof(hdr) || read_at(s, s->base + addr, hdr, hdr_len) != 0) {
        set_err(err, err_cap, "cannot read group B-tree node");
        return -1;
    }
    if (memcmp(hdr, "TREE", 4) != 0 || hdr[4] != 0) {
        set_err(err, err_cap, "bad group B-tree signature/type");
        return -1;
    }
    uint8_t level = hdr[5];
    uint16_t used = rd16(hdr + 6);
    size_t node_size = hdr_len + (size_t)used * (s->len_size + s->off_size) + s->len_size;
    if (node_size > H5SCAN_MAX_META_BYTES) {
        set_err(err, err_cap, "group B-tree node too large");
        return -1;
    }
    uint8_t *buf = (uint8_t *)malloc(node_size);
    if (!buf) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    if (read_at(s, s->base + addr, buf, node_size) != 0) {
        free(buf);
        set_err(err, err_cap, "cannot read group B-tree node body");
        return -1;
    }
    const uint8_t *p = buf + hdr_len;
    const uint8_t *end = buf + node_size;
    uint64_t *children = (uint64_t *)calloc(used ? used : 1, sizeof(uint64_t));
    if (!children) {
        free(buf);
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    for (unsigned i = 0; i < used; i++) {
        if ((size_t)(end - p) < s->len_size + s->off_size) {
            free(children);
            free(buf);
            set_err(err, err_cap, "group B-tree entries truncated");
            return -1;
        }
        p += s->len_size;
        const uint8_t *cp = p;
        if (dec_addr(s, &cp, end, &children[i]) != 0) {
            free(children);
            free(buf);
            set_err(err, err_cap, "group B-tree child truncated");
            return -1;
        }
        p += s->off_size;
    }
    free(buf);
    int rc = 0;
    if (level == 0) {
        for (unsigned i = 0; i < used && rc == 0; i++) {
            uint64_t snod_addr = children[i];
            if (snod_addr == H5SCAN_UNDEF) continue;
            uint8_t shdr[8];
            if (read_at(s, s->base + snod_addr, shdr, sizeof(shdr)) != 0) {
                set_err(err, err_cap, "cannot read symbol table node");
                rc = -1;
                break;
            }
            if (memcmp(shdr, "SNOD", 4) != 0 || shdr[4] != 1) {
                set_err(err, err_cap, "bad symbol table node signature/version");
                rc = -1;
                break;
            }
            uint16_t nsyms = rd16(shdr + 6);
            size_t ent_size = 2 * (size_t)s->off_size + 24;
            size_t body = (size_t)nsyms * ent_size;
            if (body > H5SCAN_MAX_META_BYTES) {
                set_err(err, err_cap, "symbol table node too large");
                rc = -1;
                break;
            }
            uint8_t *sbuf = (uint8_t *)malloc(body ? body : 1);
            if (!sbuf) {
                set_err(err, err_cap, "out of memory");
                rc = -1;
                break;
            }
            if (body && read_at(s, s->base + snod_addr + 8, sbuf, body) != 0) {
                free(sbuf);
                set_err(err, err_cap, "cannot read symbol table node body");
                rc = -1;
                break;
            }
            for (unsigned j = 0; j < nsyms && rc == 0; j++) {
                const uint8_t *ep = sbuf + (size_t)j * ent_size;
                const uint8_t *q = ep;
                const uint8_t *qend = ep + ent_size;
                uint64_t name_off = 0, oh_addr = 0;
                if (dec_addr(s, &q, qend, &name_off) != 0 ||
                    dec_addr(s, &q, qend, &oh_addr) != 0) {
                    set_err(err, err_cap, "symbol table entry truncated");
                    rc = -1;
                    break;
                }
                uint32_t cache_type = rd32(q);
                if (cache_type == 2) continue;
                if (name_off >= heap_size) {
                    set_err(err, err_cap, "symbol name offset out of heap");
                    rc = -1;
                    break;
                }
                const uint8_t *np = heap_data + name_off;
                size_t maxn = (size_t)(heap_size - name_off);
                const uint8_t *nul = (const uint8_t *)memchr(np, 0, maxn);
                if (!nul) {
                    set_err(err, err_cap, "unterminated symbol name");
                    rc = -1;
                    break;
                }
                size_t nlen = (size_t)(nul - np);
                if (nlen >= 512) {
                    set_err(err, err_cap, "symbol name too long");
                    rc = -1;
                    break;
                }
                char name[512];
                memcpy(name, np, nlen);
                name[nlen] = '\0';
                rc = link_vec_push(lv, name, oh_addr, err, err_cap);
            }
            free(sbuf);
        }
    } else {
        for (unsigned i = 0; i < used && rc == 0; i++) {
            rc = stab_btree_walk(s, children[i], heap_data, heap_size, lv, depth + 1, err,
                                 err_cap);
        }
    }
    free(children);
    return rc;
}

typedef struct dense_link_ctx {
    h5scan *s;
    const fh_meta *fh;
    link_vec *lv;
} dense_link_ctx;

static int dense_link_cb(const uint8_t *rec, size_t rec_size, void *udata, char *err,
                         size_t err_cap) {
    dense_link_ctx *ctx = (dense_link_ctx *)udata;
    if (rec_size < 5) {
        set_err(err, err_cap, "dense link record too short");
        return -1;
    }
    const uint8_t *heap_id = rec + 4;
    size_t id_len = rec_size - 4;
    uint8_t lbuf[4096];
    size_t llen = 0;
    if (fh_read_object(ctx->s, ctx->fh, heap_id, id_len, lbuf, sizeof(lbuf), &llen, err,
                       err_cap) != 0) {
        return -1;
    }
    char name[512];
    uint8_t ltype = 0;
    uint64_t target = H5SCAN_UNDEF;
    if (parse_link_msg(ctx->s, lbuf, llen, name, sizeof(name), &ltype, &target, err,
                       err_cap) != 0) {
        return -1;
    }
    if (ltype != 0) return 0;
    return link_vec_push(ctx->lv, name, target, err, err_cap);
}

static int walk_object(h5scan *s, uint64_t oh_addr, const char *path, unsigned depth,
                       char *err, size_t err_cap) {
    if (depth > 64) {
        set_err(err, err_cap, "group nesting too deep");
        return -1;
    }
    for (size_t i = 0; i < s->nvisited; i++) {
        if (s->visited[i] == oh_addr) return 0;
    }
    if (s->nvisited == s->visited_cap) {
        size_t ncap = s->visited_cap ? s->visited_cap * 2 : 64;
        uint64_t *p = (uint64_t *)realloc(s->visited, ncap * sizeof(*p));
        if (!p) {
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        s->visited = p;
        s->visited_cap = ncap;
    }
    s->visited[s->nvisited++] = oh_addr;

    oh_ctx ctx;
    if (parse_object_header(s, oh_addr, &ctx, err, err_cap) != 0) return -1;
    obj_meta m;
    if (parse_messages(s, &ctx, &m, err, err_cap) != 0) {
        oh_ctx_free(&ctx);
        return -1;
    }
    int rc = 0;
    if (m.has_layout && m.has_dataspace && m.has_datatype) {
        rc = add_dataset(s, &m, path, err, err_cap);
    } else if (m.has_symtab || m.has_link_info || m.has_link_msg || m.has_group_info) {
        link_vec lv;
        memset(&lv, 0, sizeof(lv));
        if (m.has_symtab) {
            size_t hdr_len = 8 + 2 * (size_t)s->len_size + s->off_size;
            uint8_t hbuf[64];
            if (hdr_len > sizeof(hbuf) ||
                read_at(s, s->base + m.symtab_heap, hbuf, hdr_len) != 0) {
                set_err(err, err_cap, "cannot read local heap header");
                rc = -1;
            } else if (memcmp(hbuf, "HEAP", 4) != 0 || hbuf[4] != 0) {
                set_err(err, err_cap, "bad local heap signature/version");
                rc = -1;
            } else {
                const uint8_t *hp = hbuf + 8;
                const uint8_t *hend = hbuf + hdr_len;
                uint64_t dsize = 0, free_off = 0, dseg = 0;
                if (dec_len(s, &hp, hend, &dsize) != 0 ||
                    dec_len(s, &hp, hend, &free_off) != 0 ||
                    dec_addr(s, &hp, hend, &dseg) != 0) {
                    set_err(err, err_cap, "local heap header truncated");
                    rc = -1;
                } else if (dsize > H5SCAN_MAX_META_BYTES) {
                    set_err(err, err_cap, "local heap too large");
                    rc = -1;
                } else {
                    uint8_t *heap_data = (uint8_t *)malloc((size_t)dsize + 1);
                    if (!heap_data) {
                        set_err(err, err_cap, "out of memory");
                        rc = -1;
                    } else {
                        if (dsize > 0 &&
                            read_at(s, s->base + dseg, heap_data, (size_t)dsize) != 0) {
                            set_err(err, err_cap, "cannot read local heap data");
                            rc = -1;
                        } else {
                            rc = stab_btree_walk(s, m.symtab_btree, heap_data, dsize, &lv,
                                                 0, err, err_cap);
                        }
                        free(heap_data);
                    }
                }
            }
        } else if (m.has_link_info && m.li_heap != H5SCAN_UNDEF) {
            fh_meta fh;
            if (fh_parse_header(s, m.li_heap, &fh, err, err_cap) != 0) {
                rc = -1;
            } else if (m.li_name_btree == H5SCAN_UNDEF) {
                fh_meta_free(&fh);
            } else {
                dense_link_ctx dctx;
                dctx.s = s;
                dctx.fh = &fh;
                dctx.lv = &lv;
                rc = bt2_iterate(s, m.li_name_btree, dense_link_cb, &dctx, err, err_cap);
                fh_meta_free(&fh);
            }
        } else {
            for (size_t i = 0; i < ctx.nmsgs && rc == 0; i++) {
                const raw_msg *msg = &ctx.msgs[i];
                if (msg->type != 6 || (msg->flags & 0x02)) continue;
                char name[512];
                uint8_t ltype = 0;
                uint64_t target = H5SCAN_UNDEF;
                if (parse_link_msg(s, msg->data, msg->size, name, sizeof(name), &ltype,
                                   &target, err, err_cap) != 0) {
                    rc = -1;
                    break;
                }
                if (ltype != 0) continue;
                rc = link_vec_push(&lv, name, target, err, err_cap);
            }
        }
        if (rc == 0 && lv.n > 1) {
            qsort(lv.items, lv.n, sizeof(link_ent), cmp_link_ent);
        }
        for (size_t i = 0; i < lv.n && rc == 0; i++) {
            rc = visit_link(s, lv.items[i].name, lv.items[i].target, path, depth, err,
                            err_cap);
        }
        link_vec_free(&lv);
    }
    oh_ctx_free(&ctx);
    return rc;
}

/* ---------------- superblock / open ---------------- */

static int find_superblock(h5scan *s, uint64_t *off_out) {
    static const uint8_t sig[8] = {0x89, 'H', 'D', 'F', '\r', '\n', 0x1a, '\n'};
    uint64_t off = 0;
    for (;;) {
        if (off + 8 <= s->file_size) {
            uint8_t b[8];
            if (read_at(s, off, b, 8) == 0 && memcmp(b, sig, 8) == 0) {
                *off_out = off;
                return 0;
            }
        }
        if (off == 0) {
            off = 512;
        } else {
            if (off > s->file_size / 2) break;
            off *= 2;
        }
        if (off > s->file_size) break;
    }
    return -1;
}

static int parse_superblock(h5scan *s, char *err, size_t err_cap) {
    uint64_t sb_off = 0;
    if (find_superblock(s, &sb_off) != 0) {
        set_err(err, err_cap, "HDF5 signature not found");
        return -1;
    }
    s->base = sb_off;
    uint8_t hdr[256];
    size_t want = sizeof(hdr);
    if (sb_off + want > s->file_size) want = (size_t)(s->file_size - sb_off);
    if (want < 16 || read_at(s, sb_off, hdr, want) != 0) {
        set_err(err, err_cap, "cannot read superblock");
        return -1;
    }
    uint8_t ver = hdr[8];
    s->sb_version = ver;
    if (ver == 0 || ver == 1) {
        s->off_size = hdr[13];
        s->len_size = hdr[14];
        s->leaf_k = rd16(hdr + 16);
        s->internal_k = rd16(hdr + 18);
        if ((s->off_size != 2 && s->off_size != 4 && s->off_size != 8) ||
            (s->len_size != 2 && s->len_size != 4 && s->len_size != 8)) {
            set_err(err, err_cap, "unsupported offset/length sizes");
            return -1;
        }
        size_t pos = (ver == 0) ? 24 : 28;
        size_t need = pos + 4 * (size_t)s->off_size + 2 * (size_t)s->off_size + 24;
        if (need > want) {
            if (sb_off + need > s->file_size || read_at(s, sb_off, hdr, need) != 0) {
                set_err(err, err_cap, "superblock v%u truncated", ver);
                return -1;
            }
        }
        const uint8_t *p = hdr + pos;
        const uint8_t *end = hdr + need;
        uint64_t base = 0, freespace = 0, eof = 0, drv = 0;
        if (dec_addr(s, &p, end, &base) != 0 || dec_addr(s, &p, end, &freespace) != 0 ||
            dec_addr(s, &p, end, &eof) != 0 || dec_addr(s, &p, end, &drv) != 0) {
            set_err(err, err_cap, "superblock v%u addresses truncated", ver);
            return -1;
        }
        uint64_t root_name = 0, root_oh = 0;
        if (dec_addr(s, &p, end, &root_name) != 0 ||
            dec_addr(s, &p, end, &root_oh) != 0) {
            set_err(err, err_cap, "superblock root entry truncated");
            return -1;
        }
        s->root_addr = root_oh;
        s->eof = eof;
        return 0;
    }
    if (ver == 2 || ver == 3) {
        s->off_size = hdr[9];
        s->len_size = hdr[10];
        if ((s->off_size != 2 && s->off_size != 4 && s->off_size != 8) ||
            (s->len_size != 2 && s->len_size != 4 && s->len_size != 8)) {
            set_err(err, err_cap, "unsupported offset/length sizes");
            return -1;
        }
        size_t need = 12 + 4 * (size_t)s->off_size + 4;
        if (need > want) {
            if (sb_off + need > s->file_size || read_at(s, sb_off, hdr, need) != 0) {
                set_err(err, err_cap, "superblock v%u truncated", ver);
                return -1;
            }
        }
        const uint8_t *p = hdr + 12;
        const uint8_t *end = hdr + need;
        uint64_t base = 0, ext = 0, eof = 0, root = 0;
        if (dec_addr(s, &p, end, &base) != 0 || dec_addr(s, &p, end, &ext) != 0 ||
            dec_addr(s, &p, end, &eof) != 0 || dec_addr(s, &p, end, &root) != 0) {
            set_err(err, err_cap, "superblock v%u addresses truncated", ver);
            return -1;
        }
        s->root_addr = root;
        s->eof = eof;
        return 0;
    }
    set_err(err, err_cap, "unsupported superblock version %u", ver);
    return -1;
}

static int cmp_ds_rec(const void *a, const void *b) {
    const ds_rec *x = (const ds_rec *)a;
    const ds_rec *y = (const ds_rec *)b;
    return strcmp(x->path, y->path);
}

h5scan *h5scan_open(const char *path, char *err, size_t err_cap) {
    if (err && err_cap) err[0] = '\0';
    if (!path) {
        set_err(err, err_cap, "null path");
        return NULL;
    }
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        set_err(err, err_cap, "cannot open %s: %s", path, strerror(errno));
        return NULL;
    }
    struct stat st;
    if (fstat(fd, &st) != 0) {
        set_err(err, err_cap, "cannot stat %s: %s", path, strerror(errno));
        close(fd);
        return NULL;
    }
    h5scan *s = (h5scan *)calloc(1, sizeof(*s));
    if (!s) {
        set_err(err, err_cap, "out of memory");
        close(fd);
        return NULL;
    }
    s->fd = fd;
    s->file_size = (uint64_t)st.st_size;
    if (parse_superblock(s, err, err_cap) != 0) {
        h5scan_close(s);
        return NULL;
    }
    if (walk_object(s, s->root_addr, "", 0, err, err_cap) != 0) {
        h5scan_close(s);
        return NULL;
    }
    if (s->ndatasets > 1) {
        qsort(s->datasets, (size_t)s->ndatasets, sizeof(ds_rec), cmp_ds_rec);
    }
    return s;
}

void h5scan_close(h5scan *s) {
    if (!s) return;
    if (s->fd >= 0) close(s->fd);
    for (uint64_t i = 0; i < s->ndatasets; i++) free(s->datasets[i].path);
    free(s->datasets);
    free(s->chunks);
    free(s->filters);
    free(s->visited);
    free(s);
}

uint64_t h5scan_file_size(const h5scan *s) { return s ? s->file_size : 0; }
uint64_t h5scan_base_addr(const h5scan *s) { return s ? s->base : 0; }
uint32_t h5scan_superblock_version(const h5scan *s) { return s ? s->sb_version : 0; }
uint64_t h5scan_num_datasets(const h5scan *s) { return s ? s->ndatasets : 0; }

int h5scan_dataset_at(const h5scan *s, uint64_t index, h5scan_dataset *out, char *err,
                      size_t err_cap) {
    if (!s || !out || index >= s->ndatasets) {
        set_err(err, err_cap, "dataset index out of range");
        return -1;
    }
    *out = s->datasets[index].ds;
    return 0;
}

int h5scan_dataset_path(const h5scan *s, uint64_t index, char *buf, size_t cap, char *err,
                        size_t err_cap) {
    if (!s || !buf || cap == 0 || index >= s->ndatasets) {
        set_err(err, err_cap, "dataset index out of range");
        return -1;
    }
    const char *p = s->datasets[index].path;
    size_t n = strlen(p);
    if (n + 1 > cap) {
        set_err(err, err_cap, "path buffer too small");
        return -1;
    }
    memcpy(buf, p, n + 1);
    return (int)n;
}

int h5scan_dataset_filter_at(const h5scan *s, uint64_t ds_index, uint32_t filter_index,
                             h5scan_filter *out, char *err, size_t err_cap) {
    if (!s || !out || ds_index >= s->ndatasets) {
        set_err(err, err_cap, "dataset index out of range");
        return -1;
    }
    const ds_rec *r = &s->datasets[ds_index];
    if (filter_index >= r->ds.nfilters) {
        set_err(err, err_cap, "filter index out of range");
        return -1;
    }
    *out = s->filters[r->filter_offset + filter_index];
    return 0;
}

uint64_t h5scan_num_chunks(const h5scan *s, uint64_t ds_index) {
    if (!s || ds_index >= s->ndatasets) return 0;
    return s->datasets[ds_index].ds.nchunks;
}

int h5scan_chunk_at(const h5scan *s, uint64_t ds_index, uint64_t chunk_index,
                    h5scan_chunk *out, char *err, size_t err_cap) {
    if (!s || !out || ds_index >= s->ndatasets) {
        set_err(err, err_cap, "dataset index out of range");
        return -1;
    }
    const h5scan_dataset *ds = &s->datasets[ds_index].ds;
    if (chunk_index >= ds->nchunks) {
        set_err(err, err_cap, "chunk index out of range");
        return -1;
    }
    *out = s->chunks[ds->chunk_offset + chunk_index];
    return 0;
}

/* ---------------- canonical dump ---------------- */

static void dump_dataset(FILE *f, const h5scan *s, uint64_t i) {
    const ds_rec *r = &s->datasets[i];
    const h5scan_dataset *d = &r->ds;
    fprintf(f, "dataset %s dtype_class=%u dtype_size=%u dtype_version=%u dtype_bitfield=%u "
               "rank=%u layout=%u layout_version=%u chunk_index=%u chunk_rank=%u "
               "storage_size=%llu contig_offset=",
            r->path, d->dtype_class, d->dtype_size, d->dtype_version, d->dtype_bitfield,
            d->rank, d->layout, d->layout_version, d->chunk_index_type, d->chunk_rank,
            (unsigned long long)d->storage_size);
    if (d->contig_offset == H5SCAN_UNDEF) {
        fprintf(f, "-");
    } else {
        fprintf(f, "%llu", (unsigned long long)d->contig_offset);
    }
    fprintf(f, " contig_size=%llu dims=", (unsigned long long)d->contig_size);
    if (d->rank == 0) {
        fprintf(f, "-");
    } else {
        for (unsigned k = 0; k < d->rank; k++) {
            if (k) fprintf(f, ",");
            fprintf(f, "%llu", (unsigned long long)d->dims[k]);
        }
    }
    fprintf(f, " max_dims=");
    if (d->rank == 0) {
        fprintf(f, "-");
    } else {
        for (unsigned k = 0; k < d->rank; k++) {
            if (k) fprintf(f, ",");
            if (d->max_dims[k] == H5SCAN_UNDEF) {
                fprintf(f, "unlimited");
            } else {
                fprintf(f, "%llu", (unsigned long long)d->max_dims[k]);
            }
        }
    }
    fprintf(f, " chunk_dims=");
    if (d->chunk_rank == 0) {
        fprintf(f, "-");
    } else {
        for (unsigned k = 0; k < d->chunk_rank; k++) {
            if (k) fprintf(f, ",");
            fprintf(f, "%llu", (unsigned long long)d->chunk_dims[k]);
        }
    }
    fprintf(f, " elem_size=%llu filters=", (unsigned long long)d->elem_size);
    if (d->nfilters == 0) {
        fprintf(f, "-");
    } else {
        for (unsigned k = 0; k < d->nfilters; k++) {
            if (k) fprintf(f, ";");
            const h5scan_filter *fl = &s->filters[r->filter_offset + k];
            fprintf(f, "%u:%u:%u", fl->id, fl->flags, fl->cd_n);
            for (unsigned j = 0; j < fl->cd_n && j < H5SCAN_MAX_CD; j++) {
                fprintf(f, "%c%u", j ? ',' : ':', fl->cd[j]);
            }
        }
    }
    fprintf(f, "\n");
    for (uint64_t c = 0; c < d->nchunks; c++) {
        const h5scan_chunk *ch = &s->chunks[d->chunk_offset + c];
        fprintf(f, "chunk %s %llu addr=", r->path, (unsigned long long)c);
        if (ch->addr == H5SCAN_UNDEF) {
            fprintf(f, "-");
        } else {
            fprintf(f, "%llu", (unsigned long long)ch->addr);
        }
        fprintf(f, " size=%llu raw_size=%llu mask=%u off=", (unsigned long long)ch->size,
                (unsigned long long)ch->raw_size, ch->filter_mask);
        if (d->rank == 0) {
            fprintf(f, "-");
        } else {
            for (unsigned k = 0; k < d->rank; k++) {
                if (k) fprintf(f, ",");
                fprintf(f, "%llu", (unsigned long long)ch->offset[k]);
            }
        }
        fprintf(f, "\n");
    }
}

int h5scan_dump_to_file(const h5scan *s, const char *out_path, char *err, size_t err_cap) {
    FILE *f = stdout;
    if (out_path && strcmp(out_path, "-") != 0) {
        f = fopen(out_path, "wb");
        if (!f) {
            set_err(err, err_cap, "cannot open output %s: %s", out_path, strerror(errno));
            return -1;
        }
    }
    fprintf(f, "H5SCAN 1\n");
    fprintf(f, "file_size %llu base %llu superblock_version %u\n",
            (unsigned long long)s->file_size, (unsigned long long)s->base,
            (unsigned)s->sb_version);
    for (uint64_t i = 0; i < s->ndatasets; i++) dump_dataset(f, s, i);
    if (f != stdout) {
        if (fclose(f) != 0) {
            set_err(err, err_cap, "cannot close output: %s", strerror(errno));
            return -1;
        }
    }
    return 0;
}

int h5scan_dump_path(const char *in_path, const char *out_path, char *err, size_t err_cap) {
    h5scan *s = h5scan_open(in_path, err, err_cap);
    if (!s) return -1;
    int rc = h5scan_dump_to_file(s, out_path, err, err_cap);
    h5scan_close(s);
    return rc;
}
