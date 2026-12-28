#include "fast5_v2.h"
#include "h5scan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

struct f5_scan {
    uint64_t file_size;
    uint64_t n_chunks;
    uint64_t cap;
    f5_chunk_info *chunks;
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

static int add_chunk(f5_scan *s, const f5_chunk_info *ci) {
    if (s->n_chunks == s->cap) {
        uint64_t ncap = s->cap ? s->cap * 2 : 64;
        f5_chunk_info *p = (f5_chunk_info *)realloc(s->chunks, (size_t)ncap * sizeof(*p));
        if (!p) return -1;
        s->chunks = p;
        s->cap = ncap;
    }
    s->chunks[s->n_chunks++] = *ci;
    return 0;
}

static int cmp_chunk(const void *a, const void *b) {
    const f5_chunk_info *x = (const f5_chunk_info *)a;
    const f5_chunk_info *y = (const f5_chunk_info *)b;
    if (x->file_offset < y->file_offset) return -1;
    if (x->file_offset > y->file_offset) return 1;
    return 0;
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
                if (add_chunk(s, &out) != 0) {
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
                if (add_chunk(s, &out) != 0) {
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
        qsort(s->chunks, (size_t)s->n_chunks, sizeof(f5_chunk_info), cmp_chunk);
        uint64_t prev_end = 0;
        for (uint64_t i = 0; i < s->n_chunks; i++) {
            if (s->chunks[i].file_offset < prev_end ||
                s->chunks[i].file_offset + s->chunks[i].stored_len > s->file_size) {
                set_err(err, err_cap, "overlapping or out-of-range chunk");
                f5_close(s);
                return NULL;
            }
            prev_end = s->chunks[i].file_offset + s->chunks[i].stored_len;
        }
    }
    return s;
}

void f5_close(f5_scan *s) {
    if (s) {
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
    *out = s->chunks[index];
    return 0;
}
