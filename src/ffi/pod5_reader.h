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

#ifdef __cplusplus
}
#endif

#endif
