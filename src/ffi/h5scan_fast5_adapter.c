#include "fast5_v2.h"
#include "h5scan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct f5_chunk_ext {
    f5_chunk_info info;
    uint64_t read_idx;
    uint64_t orig_index;
    uint32_t is_signal;
} f5_chunk_ext;

typedef struct f5_read {
    uint8_t uuid[16];
    uint32_t uuid_valid;
    uint64_t signal_bytes;
    uint64_t n_chunks;
    uint64_t *chunk_indices;
} f5_read;

struct f5_scan {
    uint64_t file_size;
    uint64_t n_chunks;
    uint64_t cap;
    f5_chunk_ext *chunks;
    uint64_t n_reads;
    uint64_t reads_cap;
    f5_read *reads;
};

static void set_err(char *err, size_t cap, const char *msg) {
    if (err && cap) snprintf(err, cap, "%s", msg);
}

static int ends_with_signal(const char *name) {
    size_t n = strlen(name);
    if (strcmp(name, "Signal") == 0) return 1;
    if (n >= 7 && strcmp(name + n - 7, "/Signal") == 0) return 1;
    return 0;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int parse_uuid36(const char *s, uint8_t out[16]) {
    int oi = 0;
    for (int i = 0; i < 36;) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (s[i] != '-') return 0;
            i++;
        } else {
            if (oi >= 16 || i + 1 >= 36) return 0;
            int hi = hex_nibble(s[i]);
            int lo = hex_nibble(s[i + 1]);
            if (hi < 0 || lo < 0) return 0;
            out[oi++] = (uint8_t)((hi << 4) | lo);
            i += 2;
        }
    }
    return oi == 16;
}

static int path_read_uuid(const char *path, uint8_t out[16]) {
    const char *p = path;
    while (*p) {
        if ((p == path || p[-1] == '/') && strncmp(p, "read_", 5) == 0) {
            if (parse_uuid36(p + 5, out)) return 1;
        }
        p++;
    }
    return 0;
}

static int find_or_add_read(f5_scan *s, const uint8_t uuid[16], int valid) {
    if (valid) {
        for (uint64_t i = 0; i < s->n_reads; i++) {
            if (s->reads[i].uuid_valid && memcmp(s->reads[i].uuid, uuid, 16) == 0) {
                return (int)i;
            }
        }
    } else {
        for (uint64_t i = 0; i < s->n_reads; i++) {
            if (!s->reads[i].uuid_valid) return (int)i;
        }
    }
    if (s->n_reads == s->reads_cap) {
        uint64_t ncap = s->reads_cap ? s->reads_cap * 2 : 16;
        f5_read *p = (f5_read *)realloc(s->reads, (size_t)ncap * sizeof(*p));
        if (!p) return -1;
        s->reads = p;
        s->reads_cap = ncap;
    }
    f5_read *r = &s->reads[s->n_reads];
    memset(r, 0, sizeof(*r));
    if (valid) memcpy(r->uuid, uuid, 16);
    r->uuid_valid = valid ? 1u : 0u;
    return (int)s->n_reads++;
}

static int add_chunk(f5_scan *s, const f5_chunk_info *ci, uint64_t read_idx,
                     uint64_t orig_index, uint32_t is_signal) {
    if (s->n_chunks == s->cap) {
        uint64_t ncap = s->cap ? s->cap * 2 : 64;
        f5_chunk_ext *p = (f5_chunk_ext *)realloc(s->chunks, (size_t)ncap * sizeof(*p));
        if (!p) return -1;
        s->chunks = p;
        s->cap = ncap;
    }
    f5_chunk_ext *e = &s->chunks[s->n_chunks++];
    e->info = *ci;
    e->read_idx = read_idx;
    e->orig_index = orig_index;
    e->is_signal = is_signal;
    return 0;
}

static int cmp_chunk(const void *a, const void *b) {
    const f5_chunk_ext *x = (const f5_chunk_ext *)a;
    const f5_chunk_ext *y = (const f5_chunk_ext *)b;
    if (x->info.file_offset < y->info.file_offset) return -1;
    if (x->info.file_offset > y->info.file_offset) return 1;
    return 0;
}

static void sort_read_chunks(f5_scan *s, f5_read *r) {
    for (uint64_t i = 1; i < r->n_chunks; i++) {
        uint64_t key = r->chunk_indices[i];
        uint64_t key_ord = s->chunks[key].orig_index;
        uint64_t j = i;
        while (j > 0 && s->chunks[r->chunk_indices[j - 1]].orig_index > key_ord) {
            r->chunk_indices[j] = r->chunk_indices[j - 1];
            j--;
        }
        r->chunk_indices[j] = key;
    }
}

f5_scan *f5_open(const char *path, char *err, size_t err_cap) {
    struct stat st;
    if (stat(path, &st) != 0) {
        set_err(err, err_cap, "stat failed");
        return NULL;
    }
    h5scan *hs = h5scan_open(path, err, err_cap);
    if (!hs) return NULL;
    f5_scan *s = (f5_scan *)calloc(1, sizeof(*s));
    if (!s) {
        set_err(err, err_cap, "out of memory");
        h5scan_close(hs);
        return NULL;
    }
    s->file_size = (uint64_t)st.st_size;
    uint64_t nds = h5scan_num_datasets(hs);
    uint64_t orig_index = 0;
    for (uint64_t di = 0; di < nds; di++) {
        h5scan_dataset ds;
        if (h5scan_dataset_at(hs, di, &ds, err, err_cap) != 0) {
            f5_close(s);
            h5scan_close(hs);
            return NULL;
        }
        char pathbuf[1024];
        if (h5scan_dataset_path(hs, di, pathbuf, sizeof(pathbuf), err, err_cap) < 0) {
            f5_close(s);
            h5scan_close(hs);
            return NULL;
        }
        int is_signal = ends_with_signal(pathbuf);
        int dtype_ok;
        if (is_signal) {
            dtype_ok = (ds.rank == 1 && ds.dtype_class == 0 && ds.dtype_size == 2);
        } else {
            dtype_ok = (ds.rank >= 1 && ds.rank <= 4 && ds.dtype_size > 0 &&
                        ds.dtype_class != 2 && ds.dtype_class != 3 &&
                        ds.dtype_class != 7 && ds.dtype_class != 9);
        }
        if (!dtype_ok) continue;
        int supported = 1;
        uint32_t filter_id = 0;
        uint32_t cd[4] = {0, 0, 0, 0};
        uint32_t cd_n = 0;
        if (ds.nfilters == 1) {
            h5scan_filter fl;
            if (h5scan_dataset_filter_at(hs, di, 0, &fl, err, err_cap) != 0) {
                f5_close(s);
                h5scan_close(hs);
                return NULL;
            }
            if (fl.id == 1 || fl.id == 32020) {
                filter_id = fl.id;
                cd_n = fl.cd_n > 4 ? 4 : fl.cd_n;
                for (uint32_t k = 0; k < cd_n; k++) cd[k] = fl.cd[k];
            } else {
                supported = 0;
            }
        } else if (ds.nfilters != 0) {
            supported = 0;
        }
        if (!supported) continue;
        uint8_t uuid[16];
        memset(uuid, 0, sizeof(uuid));
        int uuid_valid = path_read_uuid(pathbuf, uuid);
        int read_idx = find_or_add_read(s, uuid, uuid_valid);
        if (read_idx < 0) {
            set_err(err, err_cap, "out of memory");
            f5_close(s);
            h5scan_close(hs);
            return NULL;
        }
        if (is_signal && ds.rank == 1) {
            s->reads[read_idx].signal_bytes += ds.dims[0] * (uint64_t)ds.dtype_size;
        }
        if (ds.layout == H5SCAN_LAYOUT_CHUNKED) {
            uint64_t prod = 1;
            int chunk_ok = 1;
            for (uint32_t k = 0; k < ds.chunk_rank; k++) {
                if (ds.chunk_dims[k] == 0) {
                    chunk_ok = 0;
                    break;
                }
                prod *= ds.chunk_dims[k];
                if (prod > (1ULL << 28)) {
                    chunk_ok = 0;
                    break;
                }
            }
            if (!chunk_ok) continue;
            uint64_t raw64 = prod * (uint64_t)ds.dtype_size;
            if (raw64 == 0 || raw64 > (1ULL << 28)) continue;
            uint32_t raw_len = (uint32_t)raw64;
            uint64_t nc = h5scan_num_chunks(hs, di);
            for (uint64_t ci = 0; ci < nc; ci++) {
                h5scan_chunk ch;
                if (h5scan_chunk_at(hs, di, ci, &ch, err, err_cap) != 0) {
                    f5_close(s);
                    h5scan_close(hs);
                    return NULL;
                }
                if (ch.size == 0 || ch.addr == H5SCAN_UNDEF) continue;
                f5_chunk_info out;
                memset(&out, 0, sizeof(out));
                out.file_offset = ch.addr;
                out.stored_len = (uint32_t)ch.size;
                out.raw_len = raw_len;
                out.samples = (raw_len + 1) / 2;
                out.filter_id = filter_id;
                out.filter_mask = ch.filter_mask;
                out.cd_n = cd_n;
                for (int k = 0; k < 4; k++) out.cd[k] = cd[k];
                out.flags = is_signal ? 0 : 1;
                if (add_chunk(s, &out, (uint64_t)read_idx, orig_index++, is_signal ? 1u : 0u) != 0) {
                    set_err(err, err_cap, "out of memory");
                    f5_close(s);
                    h5scan_close(hs);
                    return NULL;
                }
            }
        } else if (ds.layout == H5SCAN_LAYOUT_CONTIGUOUS && is_signal) {
            if (ds.contig_offset != H5SCAN_UNDEF && ds.storage_size > 0 &&
                ds.storage_size <= (1u << 31)) {
                f5_chunk_info out;
                memset(&out, 0, sizeof(out));
                out.file_offset = ds.contig_offset;
                out.stored_len = (uint32_t)ds.storage_size;
                out.raw_len = (uint32_t)ds.storage_size;
                out.samples = (out.raw_len + 1) / 2;
                out.filter_id = 0;
                out.filter_mask = 0;
                out.cd_n = 0;
                out.flags = 0;
                if (add_chunk(s, &out, (uint64_t)read_idx, orig_index++, 1u) != 0) {
                    set_err(err, err_cap, "out of memory");
                    f5_close(s);
                    h5scan_close(hs);
                    return NULL;
                }
            }
        }
    }
    h5scan_close(hs);
    if (s->n_chunks > 1) {
        qsort(s->chunks, (size_t)s->n_chunks, sizeof(f5_chunk_ext), cmp_chunk);
        uint64_t prev_end = 0;
        for (uint64_t i = 0; i < s->n_chunks; i++) {
            if (s->chunks[i].info.file_offset < prev_end ||
                s->chunks[i].info.file_offset + s->chunks[i].info.stored_len > s->file_size) {
                set_err(err, err_cap, "overlapping or out-of-range chunk");
                f5_close(s);
                return NULL;
            }
            prev_end = s->chunks[i].info.file_offset + s->chunks[i].info.stored_len;
        }
    }
    for (uint64_t i = 0; i < s->n_reads; i++) {
        s->reads[i].n_chunks = 0;
        s->reads[i].chunk_indices = NULL;
    }
    for (uint64_t i = 0; i < s->n_chunks; i++) {
        uint64_t ri = s->chunks[i].read_idx;
        if (ri < s->n_reads) s->reads[ri].n_chunks++;
    }
    for (uint64_t i = 0; i < s->n_reads; i++) {
        if (s->reads[i].n_chunks > 0) {
            s->reads[i].chunk_indices = (uint64_t *)malloc((size_t)s->reads[i].n_chunks * sizeof(uint64_t));
            if (!s->reads[i].chunk_indices) {
                set_err(err, err_cap, "out of memory");
                f5_close(s);
                return NULL;
            }
        }
        s->reads[i].n_chunks = 0;
    }
    for (uint64_t i = 0; i < s->n_chunks; i++) {
        uint64_t ri = s->chunks[i].read_idx;
        if (ri < s->n_reads) {
            f5_read *r = &s->reads[ri];
            r->chunk_indices[r->n_chunks++] = i;
        }
    }
    for (uint64_t i = 0; i < s->n_reads; i++) {
        sort_read_chunks(s, &s->reads[i]);
    }
    return s;
}

void f5_close(f5_scan *s) {
    if (s) {
        if (s->reads) {
            for (uint64_t i = 0; i < s->n_reads; i++) free(s->reads[i].chunk_indices);
            free(s->reads);
        }
        free(s->chunks);
        free(s);
    }
}

uint64_t f5_file_size(const f5_scan *s) { return s ? s->file_size : 0; }
uint64_t f5_num_chunks(const f5_scan *s) { return s ? s->n_chunks : 0; }

int f5_chunk_info_at(const f5_scan *s, uint64_t index, f5_chunk_info *out, char *err,
                     size_t err_cap) {
    if (!s || !out || index >= s->n_chunks) {
        set_err(err, err_cap, "chunk index out of range");
        return -1;
    }
    *out = s->chunks[index].info;
    return 0;
}

uint64_t f5_num_reads(const f5_scan *s) { return s ? s->n_reads : 0; }

int f5_read_info_at(const f5_scan *s, uint64_t read_index, f5_read_info *out,
                    char *err, size_t err_cap) {
    if (!s || !out || read_index >= s->n_reads) {
        set_err(err, err_cap, "read index out of range");
        return -1;
    }
    const f5_read *r = &s->reads[read_index];
    memset(out, 0, sizeof(*out));
    memcpy(&out->uuid_lo, r->uuid, 8);
    memcpy(&out->uuid_hi, r->uuid + 8, 8);
    out->uuid_valid = r->uuid_valid;
    out->signal_bytes = r->signal_bytes;
    out->n_chunks = r->n_chunks;
    return 0;
}

int64_t f5_read_chunk_at(const f5_scan *s, uint64_t read_index, uint64_t chunk_pos,
                         char *err, size_t err_cap) {
    if (!s || read_index >= s->n_reads) {
        set_err(err, err_cap, "read index out of range");
        return -1;
    }
    const f5_read *r = &s->reads[read_index];
    if (chunk_pos >= r->n_chunks) {
        set_err(err, err_cap, "read chunk index out of range");
        return -1;
    }
    uint64_t gi = r->chunk_indices[chunk_pos];
    uint64_t packed = (gi << 1) | (s->chunks[gi].is_signal ? 1u : 0u);
    return (int64_t)packed;
}
