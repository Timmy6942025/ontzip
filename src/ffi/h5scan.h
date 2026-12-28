#ifndef ONTZIP_H5SCAN_H
#define ONTZIP_H5SCAN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define H5SCAN_MAX_RANK 8
#define H5SCAN_MAX_FILTERS 32
#define H5SCAN_MAX_CD 8

#define H5SCAN_UNDEF UINT64_MAX

#define H5SCAN_LAYOUT_COMPACT 0
#define H5SCAN_LAYOUT_CONTIGUOUS 1
#define H5SCAN_LAYOUT_CHUNKED 2
#define H5SCAN_LAYOUT_VIRTUAL 3

#define H5SCAN_IDX_NONE 0xffffffffu
#define H5SCAN_IDX_BTREE 0
#define H5SCAN_IDX_SINGLE 1
#define H5SCAN_IDX_IMPLICIT 2
#define H5SCAN_IDX_FARRAY 3
#define H5SCAN_IDX_EARRAY 4
#define H5SCAN_IDX_BT2 5

typedef struct h5scan_filter {
    uint16_t id;
    uint16_t flags;
    uint16_t cd_n;
    uint16_t reserved;
    uint32_t cd[H5SCAN_MAX_CD];
} h5scan_filter;

typedef struct h5scan_chunk {
    uint64_t addr;
    uint64_t size;
    uint64_t raw_size;
    uint32_t filter_mask;
    uint32_t index;
    uint64_t offset[H5SCAN_MAX_RANK];
} h5scan_chunk;

typedef struct h5scan_dataset {
    uint32_t dtype_class;
    uint32_t dtype_size;
    uint32_t dtype_version;
    uint32_t dtype_bitfield;
    uint32_t rank;
    uint32_t layout;
    uint32_t layout_version;
    uint32_t chunk_index_type;
    uint32_t chunk_rank;
    uint32_t nfilters;
    uint64_t dims[H5SCAN_MAX_RANK];
    uint64_t max_dims[H5SCAN_MAX_RANK];
    uint64_t chunk_dims[H5SCAN_MAX_RANK];
    uint64_t elem_size;
    uint64_t storage_size;
    uint64_t contig_offset;
    uint64_t contig_size;
    uint64_t nchunks;
    uint64_t chunk_offset;
} h5scan_dataset;

typedef struct h5scan h5scan;

h5scan *h5scan_open(const char *path, char *err, size_t err_cap);
void h5scan_close(h5scan *s);

uint64_t h5scan_file_size(const h5scan *s);
uint64_t h5scan_base_addr(const h5scan *s);
uint32_t h5scan_superblock_version(const h5scan *s);
uint64_t h5scan_num_datasets(const h5scan *s);

int h5scan_dataset_at(const h5scan *s, uint64_t index, h5scan_dataset *out,
                      char *err, size_t err_cap);
int h5scan_dataset_path(const h5scan *s, uint64_t index, char *buf, size_t cap,
                        char *err, size_t err_cap);
int h5scan_dataset_filter_at(const h5scan *s, uint64_t ds_index, uint32_t filter_index,
                             h5scan_filter *out, char *err, size_t err_cap);
uint64_t h5scan_num_chunks(const h5scan *s, uint64_t ds_index);
int h5scan_chunk_at(const h5scan *s, uint64_t ds_index, uint64_t chunk_index,
                    h5scan_chunk *out, char *err, size_t err_cap);

int h5scan_dump_to_file(const h5scan *s, const char *out_path, char *err, size_t err_cap);
int h5scan_dump_path(const char *in_path, const char *out_path, char *err, size_t err_cap);

#ifdef __cplusplus
}
#endif

#endif
