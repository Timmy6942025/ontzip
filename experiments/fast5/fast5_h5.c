#include "fast5_h5.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <zlib.h>
#include <zstd.h>
#include "hdf5.h"

typedef struct vbz_opts {
    uint8_t perform_delta_zig_zag;
    uint32_t integer_size;
    uint32_t zstd_compression_level;
    uint32_t vbz_version;
} vbz_opts;

extern uint32_t vbz_compress_sized(const void *source, uint32_t source_size,
                                   void *destination, uint32_t destination_capacity,
                                   const vbz_opts *options);
extern uint32_t vbz_decompress_sized(const void *source, uint32_t source_size,
                                     void *destination, uint32_t destination_capacity,
                                     const vbz_opts *options);
extern uint32_t vbz_max_compressed_size(uint32_t source_size, const vbz_opts *options);

struct f5_scan {
    uint64_t file_size;
    uint64_t n_chunks;
    uint64_t cap;
    f5_chunk_info *chunks;
};

static void set_err(char *err, size_t cap, const char *msg) {
    if (err && cap) {
        snprintf(err, cap, "%s", msg);
    }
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

static herr_t visit_cb(hid_t obj, const char *name, const H5O_info2_t *info, void *op_data) {
    f5_scan *s = (f5_scan *)op_data;
    if (info->type != H5O_TYPE_DATASET) return 0;
    if (!ends_with_signal(name)) return 0;

    hid_t ds = H5Dopen2(obj, name, H5P_DEFAULT);
    if (ds < 0) return 0;

    hid_t dspace = H5Dget_space(ds);
    hid_t dtype = H5Dget_type(ds);
    hid_t dcpl = H5Dget_create_plist(ds);
    int ok = 0;
    if (dspace >= 0 && dtype >= 0 && dcpl >= 0) {
        int rank = H5Sget_simple_extent_ndims(dspace);
        H5T_class_t cls = H5Tget_class(dtype);
        size_t tsize = H5Tget_size(dtype);
        if (rank == 1 && cls == H5T_INTEGER && tsize == 2) {
            H5D_layout_t layout = H5Pget_layout(dcpl);
            int nf = H5Pget_nfilters(dcpl);
            uint32_t filter_id = 0;
            uint32_t cd[4] = {0, 0, 0, 0};
            uint32_t cd_n = 0;
            int supported = 1;
            if (nf == 1) {
                unsigned fflags = 0;
                size_t ncd = 4;
                unsigned vals[4] = {0, 0, 0, 0};
                char fname[64];
                unsigned fcfg = 0;
                H5Z_filter_t fid = H5Pget_filter2(dcpl, 0, &fflags, &ncd, vals,
                                                  sizeof(fname), fname, &fcfg);
                if (fid == 1 || fid == 32020) {
                    filter_id = (uint32_t)fid;
                    cd_n = (uint32_t)(ncd > 4 ? 4 : ncd);
                    for (uint32_t k = 0; k < cd_n; k++) cd[k] = vals[k];
                } else {
                    supported = 0;
                }
            } else if (nf != 0) {
                supported = 0;
            }
            if (supported && layout == H5D_CHUNKED) {
                hsize_t chunk[4] = {0, 0, 0, 0};
                int nd = H5Pget_chunk(dcpl, 4, chunk);
                if (nd >= 1 && chunk[0] > 0 && chunk[0] <= (1u << 28)) {
                    uint32_t raw_len = (uint32_t)(chunk[0] * 2);
                    hsize_t nchunks = 0;
                    if (H5Dget_num_chunks(ds, H5S_ALL, &nchunks) >= 0) {
                        for (hsize_t i = 0; i < nchunks; i++) {
                            hsize_t off[4] = {0, 0, 0, 0};
                            unsigned fmask = 0;
                            haddr_t addr = 0;
                            hsize_t size = 0;
                            if (H5Dget_chunk_info(ds, H5S_ALL, i, off, &fmask, &addr, &size) < 0) continue;
                            if (size == 0 || addr == HADDR_UNDEF) continue;
                            f5_chunk_info ci;
                            memset(&ci, 0, sizeof(ci));
                            ci.file_offset = (uint64_t)addr;
                            ci.stored_len = (uint32_t)size;
                            ci.raw_len = raw_len;
                            ci.samples = raw_len / 2;
                            ci.filter_id = filter_id;
                            ci.filter_mask = (uint32_t)fmask;
                            ci.cd_n = cd_n;
                            for (int k = 0; k < 4; k++) ci.cd[k] = cd[k];
                            if (add_chunk(s, &ci) != 0) { ok = -1; break; }
                        }
                        if (ok == 0) ok = 1;
                    }
                }
            } else if (supported && layout == H5D_CONTIGUOUS) {
                haddr_t addr = H5Dget_offset(ds);
                hsize_t size = H5Dget_storage_size(ds);
                if (addr != HADDR_UNDEF && size > 0 && size <= (1u << 31)) {
                    f5_chunk_info ci;
                    memset(&ci, 0, sizeof(ci));
                    ci.file_offset = (uint64_t)addr;
                    ci.stored_len = (uint32_t)size;
                    ci.raw_len = (uint32_t)size;
                    ci.samples = ci.raw_len / 2;
                    ci.filter_id = 0;
                    ci.filter_mask = 0;
                    ci.cd_n = 0;
                    if (add_chunk(s, &ci) == 0) ok = 1;
                }
            }
        }
    }
    if (dcpl >= 0) H5Pclose(dcpl);
    if (dtype >= 0) H5Tclose(dtype);
    if (dspace >= 0) H5Sclose(dspace);
    H5Dclose(ds);
    return ok < 0 ? -1 : 0;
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
    f5_scan *s = (f5_scan *)calloc(1, sizeof(*s));
    if (!s) {
        set_err(err, err_cap, "out of memory");
        return NULL;
    }
    s->file_size = (uint64_t)st.st_size;
    hid_t f = H5Fopen(path, H5F_ACC_RDONLY, H5P_DEFAULT);
    if (f < 0) {
        set_err(err, err_cap, "H5Fopen failed");
        free(s);
        return NULL;
    }
    herr_t rc = H5Ovisit3(f, H5_INDEX_NAME, H5_ITER_NATIVE, visit_cb, s, H5O_INFO_BASIC);
    H5Fclose(f);
    if (rc < 0) {
        set_err(err, err_cap, "H5Ovisit3 failed");
        free(s->chunks);
        free(s);
        return NULL;
    }
    if (s->n_chunks > 1) {
        qsort(s->chunks, (size_t)s->n_chunks, sizeof(f5_chunk_info), cmp_chunk);
        uint64_t prev_end = 0;
        for (uint64_t i = 0; i < s->n_chunks; i++) {
            if (s->chunks[i].file_offset < prev_end ||
                s->chunks[i].file_offset + s->chunks[i].stored_len > s->file_size) {
                set_err(err, err_cap, "overlapping or out-of-range chunk");
                free(s->chunks);
                free(s);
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

int f5_chunk_info_at(const f5_scan *s, uint64_t index, f5_chunk_info *out,
                     char *err, size_t err_cap) {
    if (!s || !out || index >= s->n_chunks) {
        set_err(err, err_cap, "chunk index out of range");
        return -1;
    }
    *out = s->chunks[index];
    return 0;
}

static vbz_opts make_vbz_opts(const uint32_t *cd, uint32_t cd_n) {
    vbz_opts o;
    o.vbz_version = cd_n > 0 ? cd[0] : 0;
    o.integer_size = cd_n > 1 ? cd[1] : 2;
    o.perform_delta_zig_zag = (cd_n > 2 ? cd[2] : 1) ? 1 : 0;
    o.zstd_compression_level = cd_n > 3 ? cd[3] : 1;
    return o;
}

int64_t f5_chunk_raw(const uint8_t *stored, size_t stored_len, uint32_t filter_id,
                     uint32_t filter_mask, uint32_t cd0, uint32_t cd1, uint32_t cd2,
                     uint32_t cd3, uint32_t cd_n, uint32_t raw_len, uint8_t *out,
                     size_t out_cap, char *err, size_t err_cap) {
    uint32_t cd[4] = {cd0, cd1, cd2, cd3};
    if (!stored || !out || out_cap < raw_len) {
        set_err(err, err_cap, "bad raw buffer");
        return -1;
    }
    if (filter_mask != 0 || filter_id == 0) {
        if (stored_len != raw_len) {
            set_err(err, err_cap, "unfiltered chunk length mismatch");
            return -1;
        }
        memcpy(out, stored, raw_len);
        return (int64_t)raw_len;
    }
    if (filter_id == 1) {
        uLongf dl = (uLongf)raw_len;
        int zr = uncompress(out, &dl, stored, (uLong)stored_len);
        if (zr != Z_OK || dl != raw_len) {
            set_err(err, err_cap, "deflate inflate failed");
            return -1;
        }
        return (int64_t)raw_len;
    }
    if (filter_id == 32020) {
        vbz_opts o = make_vbz_opts(cd, cd_n);
        uint32_t r = vbz_decompress_sized(stored, (uint32_t)stored_len, out, raw_len, &o);
        if (r != raw_len) {
            set_err(err, err_cap, "vbz decompress failed");
            return -1;
        }
        return (int64_t)raw_len;
    }
    set_err(err, err_cap, "unsupported filter");
    return -1;
}

int64_t f5_chunk_encode(const uint8_t *raw, size_t raw_len, uint32_t filter_id,
                        uint32_t filter_mask, uint32_t cd0, uint32_t cd1, uint32_t cd2,
                        uint32_t cd3, uint32_t cd_n, uint8_t *out, size_t out_cap,
                        char *err, size_t err_cap) {
    uint32_t cd[4] = {cd0, cd1, cd2, cd3};
    if (!raw || !out) {
        set_err(err, err_cap, "null buffer");
        return -1;
    }
    if (filter_mask != 0 || filter_id == 0) {
        if (out_cap < raw_len) {
            set_err(err, err_cap, "output buffer too small");
            return -1;
        }
        memcpy(out, raw, raw_len);
        return (int64_t)raw_len;
    }
    if (filter_id == 1) {
        uLongf cl = (uLongf)out_cap;
        int level = cd_n > 0 ? (int)cd[0] : 6;
        if (level < 0 || level > 9) level = 6;
        int zr = compress2(out, &cl, raw, (uLong)raw_len, level);
        if (zr != Z_OK) {
            set_err(err, err_cap, "deflate compress failed");
            return -1;
        }
        return (int64_t)cl;
    }
    if (filter_id == 32020) {
        vbz_opts o = make_vbz_opts(cd, cd_n);
        uint32_t r = vbz_compress_sized(raw, (uint32_t)raw_len, out, (uint32_t)out_cap, &o);
        if (r > out_cap) {
            set_err(err, err_cap, "vbz compress failed");
            return -1;
        }
        return (int64_t)r;
    }
    set_err(err, err_cap, "unsupported filter");
    return -1;
}

size_t f5_zstd_bound(size_t n) { return ZSTD_compressBound(n); }

int64_t f5_zstd_compress(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, int level, char *err, size_t err_cap) {
    size_t r = ZSTD_compress(out, out_cap, src, n, level);
    if (ZSTD_isError(r)) {
        set_err(err, err_cap, ZSTD_getErrorName(r));
        return -1;
    }
    return (int64_t)r;
}

int64_t f5_zstd_decompress(const uint8_t *src, size_t n, uint8_t *out,
                           size_t out_cap, char *err, size_t err_cap) {
    size_t r = ZSTD_decompress(out, out_cap, src, n);
    if (ZSTD_isError(r)) {
        set_err(err, err_cap, ZSTD_getErrorName(r));
        return -1;
    }
    return (int64_t)r;
}

static uint32_t crc32c_table[256];
static int crc32c_init_done = 0;

static void crc32c_init(void) {
    if (crc32c_init_done) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) {
            c = (c & 1) ? (0x82F63B78u ^ (c >> 1)) : (c >> 1);
        }
        crc32c_table[i] = c;
    }
    crc32c_init_done = 1;
}

uint32_t f5_crc32c(const uint8_t *data, size_t n) {
    crc32c_init();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c = crc32c_table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

uint64_t f5_peak_rss_kb(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return 0;
    return (uint64_t)ru.ru_maxrss / 1024;
}
