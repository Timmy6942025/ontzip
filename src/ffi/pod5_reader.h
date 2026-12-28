#ifndef ONTZIP_POD5_READER_H
#define ONTZIP_POD5_READER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct pod5_reader pod5_reader;

typedef struct pod5_read_meta {
    uint8_t read_id[16];
    uint16_t channel;
    uint8_t well;
    uint8_t pore_type;
    uint8_t end_reason;
    uint8_t forced;
    int32_t read_number;
    int64_t start_sample;
    float offset;
    float scale;
    float median_before;
    float reserved;
    uint32_t n_samples;
    uint32_t signal_rows;
} pod5_read_meta;

pod5_reader *pod5_open(const char *path, char *err, size_t err_cap);
void pod5_close(pod5_reader *r);
uint64_t pod5_num_reads(const pod5_reader *r);
uint64_t pod5_num_samples(const pod5_reader *r);

int pod5_read_meta_at(pod5_reader *r, uint64_t index, pod5_read_meta *out,
                      char *err, size_t err_cap);

int64_t pod5_read_signal_at(pod5_reader *r, uint64_t index, int16_t *out,
                            size_t out_cap, char *err, size_t err_cap);

int64_t pod5_to_ontr(const char *in_path, const char *out_path, uint64_t stride,
                     uint64_t limit, char *err, size_t err_cap);

size_t vbz_compress_bound(size_t n_samples);
int64_t vbz_compress_into(const int16_t *samples, size_t n_samples, uint8_t *out,
                          size_t out_cap, uint8_t *scratch, size_t scratch_cap);
int64_t vbz_compress(const int16_t *samples, size_t n_samples, uint8_t *out,
                     size_t out_cap);
int64_t vbz_decompress(const uint8_t *comp, size_t comp_len, int16_t *out,
                       size_t out_cap);
int64_t vbz_compress_le_into(const uint8_t *samples_le, size_t samples_bytes,
                             uint8_t *out, size_t out_cap, uint8_t *scratch,
                             size_t scratch_cap);
int64_t vbz_compress_legacy_into(const int16_t *samples, size_t n_samples,
                                 uint8_t *out, size_t out_cap, uint8_t *scratch,
                                 size_t scratch_cap);
int64_t vbz_compress_legacy_le_into(const uint8_t *samples_le, size_t samples_bytes,
                                    uint8_t *out, size_t out_cap, uint8_t *scratch,
                                    size_t scratch_cap);

typedef struct pod5_layout pod5_layout;

typedef struct pod5_blob_info {
    uint64_t orig_offset;
    uint32_t orig_len;
    uint32_t samples;
    uint8_t kind;
    uint8_t fallback;
    uint16_t reserved;
    uint32_t read_idx;
} pod5_blob_info;

pod5_layout *pod5_layout_open_path(const char *path, char *err, size_t err_cap);
/* Borrows data: the caller must keep it alive until pod5_layout_close. */
pod5_layout *pod5_layout_open_mem(const uint8_t *data, size_t len, char *err,
                                  size_t err_cap);
void pod5_layout_close(pod5_layout *l);
uint64_t pod5_layout_file_size(const pod5_layout *l);
uint64_t pod5_layout_skeleton_len(const pod5_layout *l);
uint64_t pod5_layout_num_blobs(const pod5_layout *l);
uint64_t pod5_layout_total_samples(const pod5_layout *l);
int pod5_layout_skeleton(const pod5_layout *l, uint8_t *out, size_t out_cap,
                         char *err, size_t err_cap);
int pod5_layout_blob_info(const pod5_layout *l, uint64_t index,
                          pod5_blob_info *out, char *err, size_t err_cap);
int64_t pod5_layout_blob_bytes(const pod5_layout *l, uint64_t index, uint8_t *out,
                               size_t out_cap, char *err, size_t err_cap);
int64_t pod5_layout_blob_samples_bytes(const pod5_layout *l, uint64_t index,
                                       uint8_t *out, size_t out_cap, char *err,
                                       size_t err_cap);

int64_t pod5_metadata_read_ids(const uint8_t *md, size_t md_len,
                               uint8_t *out_ids, size_t out_cap,
                               char *err, size_t err_cap);

#ifdef __cplusplus
}
#endif

#endif
