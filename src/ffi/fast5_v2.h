#ifndef ONTZIP_FAST5_V2_H
#define ONTZIP_FAST5_V2_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct f5_chunk_info {
    uint64_t file_offset;
    uint32_t stored_len;
    uint32_t raw_len;
    uint32_t samples;
    uint32_t filter_id;
    uint32_t filter_mask;
    uint32_t cd[4];
    uint32_t cd_n;
    uint32_t flags;
    uint32_t reserved;
} f5_chunk_info;

typedef struct f5_read_info {
    uint64_t uuid_lo;
    uint64_t uuid_hi;
    uint32_t uuid_valid;
    uint32_t reserved;
    uint64_t signal_bytes;
    uint64_t n_chunks;
} f5_read_info;

typedef struct f5_scan f5_scan;

f5_scan *f5_open(const char *path, char *err, size_t err_cap);
void f5_close(f5_scan *s);
uint64_t f5_file_size(const f5_scan *s);
uint64_t f5_num_chunks(const f5_scan *s);
int f5_chunk_info_at(const f5_scan *s, uint64_t index, f5_chunk_info *out,
                     char *err, size_t err_cap);
uint64_t f5_num_reads(const f5_scan *s);
int f5_read_info_at(const f5_scan *s, uint64_t read_index, f5_read_info *out,
                    char *err, size_t err_cap);
int64_t f5_read_chunk_at(const f5_scan *s, uint64_t read_index, uint64_t chunk_pos,
                         char *err, size_t err_cap);

int64_t f5_chunk_raw(const uint8_t *stored, size_t stored_len, uint32_t filter_id,
                     uint32_t filter_mask, uint32_t cd0, uint32_t cd1, uint32_t cd2,
                     uint32_t cd3, uint32_t cd_n, uint32_t raw_len, uint8_t *out,
                     size_t out_cap, char *err, size_t err_cap);

int64_t f5_chunk_encode_variant(const uint8_t *raw, size_t raw_len, uint32_t filter_id,
                                uint32_t filter_mask, uint32_t cd0, uint32_t cd1,
                                uint32_t cd2, uint32_t cd3, uint32_t cd_n,
                                uint32_t variant, uint32_t vbz_ver, uint8_t *out,
                                size_t out_cap, char *err, size_t err_cap);

uint64_t f5_peak_rss_kb(void);

size_t f5_zstd_bound(size_t n);
int64_t f5_zstd_compress(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, int level, char *err, size_t err_cap);
int64_t f5_zstd_decompress(const uint8_t *src, size_t n, uint8_t *out,
                           size_t out_cap, char *err, size_t err_cap);
uint32_t f5_crc32c(const uint8_t *data, size_t n);
void f5_hash128(const uint8_t *data, size_t n, uint8_t *out16, size_t out_cap);

#ifdef __cplusplus
}
#endif

#endif
